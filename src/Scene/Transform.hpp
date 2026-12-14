#pragma once

#include <glm/mat4x4.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace vr {

struct Transform {
    glm::vec3 position{0.0F};
    glm::quat rotation{1.0F, 0.0F, 0.0F, 0.0F};
    glm::vec3 scale{1.0F};

    void validate() const;
    [[nodiscard]] glm::quat normalizedRotation() const;
    [[nodiscard]] glm::mat4 matrix() const;
};

} // namespace vr
