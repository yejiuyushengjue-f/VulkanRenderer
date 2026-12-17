#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <cstdint>

namespace vr {

class Material;
class Mesh;

struct RenderObject {
    const Mesh* mesh = nullptr;
    const Material* material = nullptr;
    glm::mat4 model{1.0F};
    uint32_t first{}, count{};
    glm::vec3 center{};
};

} // namespace vr
