#include "Resource/ResourceCache.hpp"

#include "Core/RuntimePaths.hpp"
#include "Resource/Mesh.hpp"
#include "Resource/Texture.hpp"

#include <filesystem>
#include <stdexcept>

namespace vr {

ResourceCache::~ResourceCache() = default;

namespace {

std::filesystem::path resolvedPath(std::string_view relativePath)
{
    return std::filesystem::weakly_canonical(runtimeFile(relativePath));
}

} // namespace

const Mesh& ResourceCache::loadMesh(std::string_view relativePath, ObjVertexColors colors)
{
    const auto path = resolvedPath(relativePath);
    const auto key = std::pair{path.generic_string(), colors};
    if (const auto entry = meshes_.find(key); entry != meshes_.end()) {
        return *entry->second;
    }
    try {
        auto resource = std::make_unique<Mesh>(*device_, path, colors);
        const Mesh& result = *resource;
        meshes_.emplace(key, std::move(resource));
        return result;
    } catch (const std::exception& error) {
        throw std::runtime_error("Failed to load mesh '" + path.string() + "': " + error.what());
    }
}

const Texture& ResourceCache::loadTexture(std::string_view relativePath)
{
    const auto path = resolvedPath(relativePath);
    const std::string key = path.generic_string();
    if (const auto entry = textures_.find(key); entry != textures_.end()) {
        return *entry->second;
    }
    try {
        auto resource = std::make_unique<Texture>(*device_, path);
        const Texture& result = *resource;
        textures_.emplace(key, std::move(resource));
        return result;
    } catch (const std::exception& error) {
        throw std::runtime_error("Failed to load texture '" + path.string() + "': " + error.what());
    }
}

const Mesh& ResourceCache::uploadMesh(const std::string& name, const MeshData& data)
{
    const auto key = std::pair{name, ObjVertexColors::Ignore};
    if (auto it = meshes_.find(key); it != meshes_.end()) return *it->second;
    return *meshes_.emplace(key, std::make_unique<Mesh>(*device_,data)).first->second;
}

const Texture& ResourceCache::uploadTexture(std::string key, std::span<const std::byte> data, bool srgb, Sampling s, bool raw)
{
    for (int value : {int(srgb), s.mag, s.min, s.u, s.v}) key += "/" + std::to_string(value);
    if (auto it = textures_.find(key); it != textures_.end()) return *it->second;
    auto texture = std::make_unique<Texture>(*device_,data,srgb,s,raw);
    return *textures_.emplace(key,std::move(texture)).first->second;
}
} // namespace vr
