#pragma once

#include "Resource/Buffer.hpp"
#include "Resource/MemoryAllocator.hpp"
#include "Resource/Vertex.hpp"

#include <filesystem>
#include <vector>

namespace vr {

class VulkanDevice;
enum class ObjVertexColors { Ignore, Read };

struct Primitive {
    uint32_t firstIndex{}, count{};
    size_t material{};
    glm::vec3 low{}, high{};
};
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<Primitive> primitives;
};

class Mesh {
public:
    Mesh(VulkanDevice& device, const std::filesystem::path& path,
         ObjVertexColors colors = ObjVertexColors::Ignore);

    Mesh(VulkanDevice&, const MeshData&);
    const auto& primitives() const { return primitives_; }
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    [[nodiscard]] vk::Buffer vertexBuffer() const noexcept { return vertexBuffer_.handle(); }
    [[nodiscard]] vk::Buffer indexBuffer() const noexcept { return indexBuffer_.handle(); }
    [[nodiscard]] uint32_t indexCount() const noexcept { return indexCount_; }

private:
    void upload(VulkanDevice&, const std::vector<Vertex>&, const std::vector<uint32_t>&);
    std::vector<Primitive> primitives_;
    VulkanDevice* device_;
    MemoryAllocator allocator_;
    Buffer vertexBuffer_;
    Buffer indexBuffer_;
    uint32_t indexCount_ = 0;
};

} // namespace vr

