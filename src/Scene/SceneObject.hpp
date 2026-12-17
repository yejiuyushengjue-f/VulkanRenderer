#pragma once

#include "Scene/Transform.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace vr {

class Material;
class Mesh;

struct ObjectId {
    uint64_t value = 0;
    [[nodiscard]] explicit operator bool() const noexcept { return value != 0; }
    friend bool operator==(ObjectId, ObjectId) = default;
};

struct SceneObject {
    ObjectId id{};
    std::string name;
    Transform transform;
    const Mesh* mesh = nullptr;
    const Material* material = nullptr;
    bool visible = true;
    glm::mat4 importedWorld{1};
    std::vector<const Material*> defaults{};
};

} // namespace vr
