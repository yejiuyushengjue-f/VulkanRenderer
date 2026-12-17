#pragma once

#include "RendererConfig.hpp"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace vr {

class Window;

class Camera {
public:
    void fit(glm::vec3 center, float radius);
    void setHome(const glm::vec3& position, const glm::vec3& target);
    void update(Window& window, float deltaSeconds);
    [[nodiscard]] glm::mat4 viewMatrix() const;
    [[nodiscard]] glm::mat4 projectionMatrix(float aspectRatio) const;

    glm::vec3 position() const { return position_; }
    void reset();
    [[nodiscard]] glm::vec3 forward() const;

private:
    glm::vec3 homePosition_{
        config::cameraPosition[0], config::cameraPosition[1], config::cameraPosition[2]};
    float homeYawDegrees_ = config::cameraYawDegrees;
    float homePitchDegrees_ = config::cameraPitchDegrees;
    glm::vec3 position_ = homePosition_;
    float yawDegrees_ = homeYawDegrees_;
    float pitchDegrees_ = homePitchDegrees_;
    float near_ = config::cameraNearPlane, far_ = config::cameraFarPlane;
    float moveSpeed_ = config::cameraMoveSpeed;
    float mouseSensitivity_ = config::cameraMouseSensitivity;
};

} // namespace vr
