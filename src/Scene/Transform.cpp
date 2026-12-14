#include "Scene/Transform.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace vr {

namespace {

bool finite(const glm::vec3& value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool finite(const glm::quat& value)
{
    return std::isfinite(value.w) && std::isfinite(value.x) &&
           std::isfinite(value.y) && std::isfinite(value.z);
}

glm::quat normalizeWithoutOverflow(const glm::quat& value)
{
    const float maximumComponent = std::max({
        std::abs(value.w), std::abs(value.x), std::abs(value.y), std::abs(value.z)});
    if (maximumComponent == 0.0F) {
        throw std::invalid_argument("Transform rotation must be non-zero");
    }
    const glm::quat scaled = value / maximumComponent;
    const float scaledLength = std::sqrt(glm::dot(scaled, scaled));
    return scaled / scaledLength;
}

} // namespace

void Transform::validate() const
{
    if (!finite(position) || !finite(rotation) || !finite(scale)) {
        throw std::invalid_argument("Transform contains a non-finite value");
    }
    static_cast<void>(normalizeWithoutOverflow(rotation));
    if (scale.x <= 0.0F || scale.y <= 0.0F || scale.z <= 0.0F) {
        throw std::invalid_argument("Transform scale components must be positive");
    }
}

glm::quat Transform::normalizedRotation() const
{
    if (!finite(rotation)) {
        throw std::invalid_argument("Transform rotation contains a non-finite value");
    }
    return normalizeWithoutOverflow(rotation);
}

glm::mat4 Transform::matrix() const
{
    validate();
    return glm::translate(glm::mat4{1.0F}, position) *
           glm::mat4_cast(normalizedRotation()) *
           glm::scale(glm::mat4{1.0F}, scale);
}

} // namespace vr
