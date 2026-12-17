#include "Scene/Camera.hpp"

#include "Core/Window.hpp"

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace vr {

void Camera::fit(glm::vec3 center, float radius)
{
    const float distance = 1.1f * radius / std::sin(glm::radians(config::cameraFieldOfViewDegrees * 0.5f));
    near_ = radius * 0.005f;
    far_ = distance + radius * 50;
    moveSpeed_ = radius;
    setHome(center + glm::normalize(glm::vec3(0.15f,-1,0.15f))*distance,center);
}

void Camera::setHome(const glm::vec3& position, const glm::vec3& target)
{
    const glm::vec3 offset = target - position;
    const float horizontal = std::hypot(offset.x, offset.y);
    if (!std::isfinite(horizontal) || !std::isfinite(offset.z) ||
        (horizontal == 0.0F && offset.z == 0.0F)) {
        throw std::invalid_argument("Invalid camera home position or target");
    }
    homePosition_ = position;
    homeYawDegrees_ = glm::degrees(std::atan2(offset.y, offset.x));
    homePitchDegrees_ = std::clamp(glm::degrees(std::atan2(offset.z, horizontal)),
                                   -config::cameraMaxPitchDegrees, config::cameraMaxPitchDegrees);
    reset();
}

void Camera::update(Window& window, float deltaSeconds)
{
    if (window.keyDown(GLFW_KEY_ESCAPE)) {
        window.requestClose();
    }
    if (window.keyDown(GLFW_KEY_R)) {
        reset();
    }

    const float speed = moveSpeed_ * deltaSeconds *
                        (window.keyDown(GLFW_KEY_LEFT_SHIFT) ? config::cameraSprintMultiplier : 1.0F);
    const glm::vec3 direction = forward();
    const glm::vec3 right = glm::normalize(glm::cross(direction, glm::vec3{0.0F, 0.0F, 1.0F}));
    if (window.keyDown(GLFW_KEY_W)) position_ += direction * speed;
    if (window.keyDown(GLFW_KEY_S)) position_ -= direction * speed;
    if (window.keyDown(GLFW_KEY_D)) position_ += right * speed;
    if (window.keyDown(GLFW_KEY_A)) position_ -= right * speed;
    if (window.keyDown(GLFW_KEY_E)) position_.z += speed;
    if (window.keyDown(GLFW_KEY_Q)) position_.z -= speed;

    const glm::dvec2 mouseDelta = window.consumeMouseDelta();
    // Fine keyboard inspection also works without capturing the pointer.
    const float turn = 60.0F * deltaSeconds;
    yawDegrees_ += turn * (window.keyDown(GLFW_KEY_J) - window.keyDown(GLFW_KEY_L));
    pitchDegrees_ += turn * (window.keyDown(GLFW_KEY_I) - window.keyDown(GLFW_KEY_K));
    yawDegrees_ += static_cast<float>(mouseDelta.x) * mouseSensitivity_;
    pitchDegrees_ -= static_cast<float>(mouseDelta.y) * mouseSensitivity_;
    pitchDegrees_ = std::clamp(
        pitchDegrees_, -config::cameraMaxPitchDegrees, config::cameraMaxPitchDegrees);
}

glm::mat4 Camera::viewMatrix() const
{
    return glm::lookAt(position_, position_ + forward(), glm::vec3{0.0F, 0.0F, 1.0F});
}

glm::mat4 Camera::projectionMatrix(float aspectRatio) const
{
    glm::mat4 projection = glm::perspective(
        glm::radians(config::cameraFieldOfViewDegrees),
        aspectRatio,
        near_, far_);
    projection[1][1] *= -1.0F;
    return projection;
}

void Camera::reset()
{
    position_ = homePosition_;
    yawDegrees_ = homeYawDegrees_;
    pitchDegrees_ = homePitchDegrees_;
}

glm::vec3 Camera::forward() const
{
    const float yaw = glm::radians(yawDegrees_);
    const float pitch = glm::radians(pitchDegrees_);
    return glm::normalize(glm::vec3{
        std::cos(yaw) * std::cos(pitch),
        std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
    });
}

} // namespace vr
