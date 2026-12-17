#pragma once

#include "Resource/Mesh.hpp"
#include "Resource/Texture.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <utility>
#include <string>
#include <string_view>
#include <unordered_map>

namespace vr {

class VulkanDevice;

class ResourceCache {
public:
    explicit ResourceCache(VulkanDevice& device) : device_(&device) {}
    ~ResourceCache();

    ResourceCache(const ResourceCache&) = delete;
    ResourceCache& operator=(const ResourceCache&) = delete;

    [[nodiscard]] const Mesh& loadMesh(std::string_view relativePath,
                                      ObjVertexColors colors = ObjVertexColors::Ignore);
    [[nodiscard]] const Texture& loadTexture(std::string_view relativePath);
    const Mesh& uploadMesh(const std::string& key, const MeshData&);
    const Texture& uploadTexture(std::string source, std::span<const std::byte>, bool srgb, Sampling, bool raw=false);
    [[nodiscard]] size_t meshCount() const noexcept { return meshes_.size(); }
    [[nodiscard]] size_t textureCount() const noexcept { return textures_.size(); }

private:
    VulkanDevice* device_;
    std::map<std::pair<std::string, ObjVertexColors>, std::unique_ptr<Mesh>> meshes_;
    std::unordered_map<std::string, std::unique_ptr<Texture>> textures_;
};

} // namespace vr
