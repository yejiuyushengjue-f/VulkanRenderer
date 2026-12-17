#pragma once
#include "Render/Material.hpp"
#include "Resource/Mesh.hpp"
#include "Resource/Texture.hpp"
#include <glm/mat4x4.hpp>
#include <optional>

namespace vr {
struct ImportedTexture {
    size_t image{};
    Sampling sampling;
};
struct ImportedMaterial {
    MaterialParameters params;
    std::array<std::optional<ImportedTexture>, SlotCount> textures;
};
struct ImportedNode {
    std::string name;
    glm::mat4 local{1}, world{1};
    std::optional<size_t> parent, mesh;
};
struct ImportedScene {
    std::vector<ImportedMaterial> materials;
    std::vector<MeshData> meshes;
    std::vector<ImportedNode> nodes;
    std::vector<std::vector<std::byte>> images;
    size_t generatedNormals{}, generatedTangents{};
};
ImportedScene loadGltf(const std::filesystem::path&);
}
