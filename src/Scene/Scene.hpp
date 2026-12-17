#pragma once

#include "Scene/SceneObject.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace vr {

class Material;
class Mesh;
struct RenderObject;

class Scene {
public:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    ObjectId addObject(const Mesh& mesh, const Material& material, const Transform& transform,
                       std::string name);
    [[nodiscard]] const SceneObject* findObject(ObjectId id) const noexcept;
    ObjectId addImported(const Mesh&, std::vector<const Material*>, glm::mat4, std::string);
    void setTransform(ObjectId id, const Transform& transform);
    void setVisible(ObjectId id, bool visible);
    void setMaterial(ObjectId id, const Material& material);
    [[nodiscard]] bool removeObject(ObjectId id);
    void clear() noexcept;
    void collectRenderObjects(std::vector<RenderObject>& output) const;

    [[nodiscard]] size_t objectCount() const noexcept { return objects_.size(); }

private:
    [[nodiscard]] SceneObject& requireObject(ObjectId id, const char* operation);

    std::vector<SceneObject> objects_;
    std::unordered_map<uint64_t, size_t> indices_;
    uint64_t nextId_ = 1;
};

} // namespace vr
