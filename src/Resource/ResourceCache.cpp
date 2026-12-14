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

} // namespace vr
