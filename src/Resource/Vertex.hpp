#pragma once

#include "Core/VulkanCommon.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstddef>

namespace vr {

struct Vertex {
    glm::vec3 position;
    glm::vec4 color{1};
    glm::vec2 textureCoordinate;
    glm::vec3 normal;
    glm::vec4 tangent{1,0,0,1};
    glm::vec2 uv1{0};

    bool operator==(const Vertex&) const = default;

    [[nodiscard]] static constexpr vk::VertexInputBindingDescription bindingDescription() noexcept
    {
        return {.binding = 0, .stride = sizeof(Vertex), .inputRate = vk::VertexInputRate::eVertex};
    }

    [[nodiscard]] static constexpr std::array<vk::VertexInputAttributeDescription, 6> attributeDescriptions() noexcept
    {
        return {{
            {.location = 0, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, position)},
            {.location = 1, .binding = 0, .format = vk::Format::eR32G32B32A32Sfloat, .offset = offsetof(Vertex, color)},
            {.location = 2, .binding = 0, .format = vk::Format::eR32G32Sfloat, .offset = offsetof(Vertex, textureCoordinate)},
            {.location = 3, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, normal)},
            {.location = 8, .binding = 0, .format = vk::Format::eR32G32B32A32Sfloat, .offset = offsetof(Vertex, tangent)},
            {.location = 9, .binding = 0, .format = vk::Format::eR32G32Sfloat, .offset = offsetof(Vertex, uv1)},
        }};
    }
};

static_assert(offsetof(Vertex, normal) == 36 && offsetof(Vertex, tangent) == 48 && sizeof(Vertex) == 72);

} // namespace vr

template<>
struct std::hash<vr::Vertex> {
    size_t operator()(const vr::Vertex& vertex) const noexcept;
};

