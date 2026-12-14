#pragma once

#include "RendererConfig.hpp"

#include <vulkan/vulkan_raii.hpp>

#include <GLFW/glfw3.h>

#include <cstdint>
#include <stdexcept>

namespace vr {

inline constexpr uint32_t kFramesInFlight = config::framesInFlight;

inline void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

} // namespace vr
