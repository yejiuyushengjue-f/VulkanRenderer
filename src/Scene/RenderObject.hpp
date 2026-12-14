#pragma once

#include <glm/mat4x4.hpp>

namespace vr {

class Material;
class Mesh;

struct RenderObject {
    const Mesh* mesh = nullptr;
    const Material* material = nullptr;
    glm::mat4 model{1.0F};
};

} // namespace vr
