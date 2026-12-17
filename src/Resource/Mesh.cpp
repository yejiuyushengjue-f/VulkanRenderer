#include "Resource/Mesh.hpp"

#include "Core/VulkanDevice.hpp"

#define TINYOBJLOADER_DISABLE_FAST_FLOAT
#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

size_t std::hash<vr::Vertex>::operator()(const vr::Vertex& vertex) const noexcept
{
    const size_t p = std::hash<glm::vec3>{}(vertex.position);
    const size_t c = std::hash<glm::vec4>{}(vertex.color);
    const size_t uv = std::hash<glm::vec2>{}(vertex.textureCoordinate);
    return ((p ^ (c << 1U)) >> 1U) ^ (uv << 1U) ^ (std::hash<glm::vec3>{}(vertex.normal) << 2U) ^ std::hash<glm::vec4>{}(vertex.tangent) ^ std::hash<glm::vec2>{}(vertex.uv1);
}

namespace vr {

Mesh::Mesh(VulkanDevice& device, const std::filesystem::path& path, ObjVertexColors colors)
    : device_(&device), allocator_(device)
{
    tinyobj::attrib_t attributes;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warning;
    std::string error;
    const std::string filename = path.string();
    const std::string baseDirectory = path.parent_path().generic_string() + '/';
    if (!tinyobj::LoadObj(&attributes, &shapes, &materials, &warning, &error,
                          filename.c_str(), baseDirectory.c_str(), true)) {
        throw std::runtime_error("Failed to load OBJ model: " + warning + error);
    }

    const bool readColors = colors == ObjVertexColors::Read;
    if (readColors && attributes.colors.size() != attributes.vertices.size()) {
        throw std::runtime_error("OBJ vertex color count does not match its positions");
    }
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::unordered_map<Vertex, uint32_t> uniqueVertices;
    const auto readVec3 = [](const auto& values, int index) {
        if (index < 0 || static_cast<size_t>(index) >= values.size() / 3) {
            throw std::runtime_error("OBJ vector index out of range");
        }
        const size_t offset = static_cast<size_t>(index) * 3;
        return glm::vec3{values[offset], values[offset + 1], values[offset + 2]};
    };
    for (const auto& shape : shapes) {
        const auto& corners = shape.mesh.indices;
        require(corners.size() % 3 == 0, "Expected triangulated OBJ");
        glm::vec3 faceNormal{};
        for (size_t i = 0; i < corners.size(); ++i) {
            const auto& index = corners[i];
            if (i % 3 == 0) {
                const auto a = readVec3(attributes.vertices, index.vertex_index);
                const auto b = readVec3(attributes.vertices, corners[i + 1].vertex_index);
                const auto c = readVec3(attributes.vertices, corners[i + 2].vertex_index);
                faceNormal = glm::cross(b - a, c - a);
            }
            auto normal = index.normal_index < 0 ? faceNormal : readVec3(attributes.normals, index.normal_index);
            if (!(glm::dot(normal, normal) > 0.0F)) normal = faceNormal;
            const float length = glm::length(normal);
            // A degenerate triangle has no geometric normal and covers no samples.
            normal = length > 0.0F && std::isfinite(length) ? normal / length : glm::vec3{0, 0, 1};
            if (index.vertex_index < 0 || index.texcoord_index < 0) {
                throw std::runtime_error("OBJ model requires positions and texture coordinates");
            }
            const size_t positionOffset = static_cast<size_t>(index.vertex_index) * 3;
            const size_t uvOffset = static_cast<size_t>(index.texcoord_index) * 2;
            if (positionOffset + 2 >= attributes.vertices.size() || uvOffset + 1 >= attributes.texcoords.size()) {
                throw std::runtime_error("OBJ model contains an out-of-range index");
            }
            const Vertex vertex{
                .position = {attributes.vertices[positionOffset], attributes.vertices[positionOffset + 1], attributes.vertices[positionOffset + 2]},
                .color = readColors ? glm::vec4{attributes.colors[positionOffset],
                    attributes.colors[positionOffset + 1], attributes.colors[positionOffset + 2], 1.0f}
                    : glm::vec4{1.0F},
                .textureCoordinate = {attributes.texcoords[uvOffset], 1.0F - attributes.texcoords[uvOffset + 1]},
                .normal = normal,
            };
            if (vertices.size() >= std::numeric_limits<uint32_t>::max()) {
                throw std::overflow_error("OBJ model has too many unique vertices");
            }
            const auto [entry, inserted] = uniqueVertices.try_emplace(vertex, static_cast<uint32_t>(vertices.size()));
            if (inserted) {
                vertices.push_back(vertex);
            }
            indices.push_back(entry->second);
        }
    }
    require(!vertices.empty() && !indices.empty(), "OBJ model contains no triangles");
    upload(device, vertices, indices);
    primitives_.push_back({0, indexCount_});
}

Mesh::Mesh(VulkanDevice& device, const MeshData& data)
    : primitives_(data.primitives), device_(&device), allocator_(device)
{
    upload(device, data.vertices, data.indices);
}

void Mesh::upload(VulkanDevice& device, const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices)
{
    indexCount_ = static_cast<uint32_t>(indices.size());

    const vk::DeviceSize vertexBytes = sizeof(Vertex) * vertices.size();
    Buffer vertexStaging(device, allocator_, vertexBytes, vk::BufferUsageFlagBits::eTransferSrc,
                         vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    vertexStaging.write(vertices.data(), static_cast<size_t>(vertexBytes));
    vertexBuffer_ = Buffer(device, allocator_, vertexBytes,
        vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    vertexStaging.copyTo(vertexBuffer_, vertexBytes);

    const vk::DeviceSize indexBytes = sizeof(uint32_t) * indices.size();
    Buffer indexStaging(device, allocator_, indexBytes, vk::BufferUsageFlagBits::eTransferSrc,
                        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    indexStaging.write(indices.data(), static_cast<size_t>(indexBytes));
    indexBuffer_ = Buffer(device, allocator_, indexBytes,
        vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    indexStaging.copyTo(indexBuffer_, indexBytes);
}

} // namespace vr

