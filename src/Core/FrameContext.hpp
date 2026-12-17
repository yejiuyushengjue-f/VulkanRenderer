#pragma once

#include "Resource/Buffer.hpp"
#include "Resource/MemoryAllocator.hpp"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <cstddef>

namespace vr {

class VulkanDevice;

enum class ShadowMode : uint32_t { Off, Hard, Pcf, Depth };

struct DebugSettings {
    int view = 0;
    int radius = 1;
    float bias = 0.00005F;
    float ambient = 0.30F;
    float direct = 0.70F;
};
inline constexpr const char* viewNames[] = {"Final", "Albedo", "World Normal", "UV", "N.L",
                                           "Shadow Map", "Shadow Visibility", "Light Space UV", "Light Space Depth",
                                           "Normal Map", "Metallic", "Roughness", "AO", "Emissive", "UV1", "Alpha"};

struct CameraUniform {
    alignas(16) glm::mat4 view{1.0F};
    alignas(16) glm::mat4 projection{1.0F};
    alignas(16) glm::vec4 toSun{};
    alignas(16) glm::mat4 lightVP{1.0F};
    alignas(16) ShadowMode shadowMode = ShadowMode::Pcf;
    DebugSettings debug{};
};

static_assert(sizeof(glm::mat4) == 64);
static_assert(offsetof(CameraUniform, view) == 0);
static_assert(offsetof(CameraUniform, projection) == 64);
static_assert(offsetof(CameraUniform, toSun) == 128);
static_assert(offsetof(CameraUniform, lightVP) == 144);
static_assert(offsetof(CameraUniform, shadowMode) == 208);
static_assert(offsetof(CameraUniform, debug) == 212);
static_assert(offsetof(DebugSettings, ambient) == 12 && sizeof(DebugSettings) == 20);
static_assert(sizeof(CameraUniform) == 240);

class FrameContext {
public:
    explicit FrameContext(VulkanDevice& device);

    FrameContext(const FrameContext&) = delete;
    FrameContext& operator=(const FrameContext&) = delete;
    FrameContext(FrameContext&&) noexcept = default;
    FrameContext& operator=(FrameContext&&) noexcept = default;

    [[nodiscard]] vk::raii::CommandBuffer& commandBuffer() noexcept { return commandBuffer_; }
    [[nodiscard]] vk::Semaphore imageAvailable() const noexcept { return *imageAvailable_; }
    [[nodiscard]] vk::Fence fence() const noexcept { return *fence_; }
    [[nodiscard]] vk::Buffer uniformBuffer() const noexcept { return cameraUniform_.handle(); }
    void writeCamera(const CameraUniform& uniform);

private:
    VulkanDevice* device_;
    MemoryAllocator allocator_;
    Buffer cameraUniform_;
    vk::raii::CommandPool commandPool_ = nullptr;
    vk::raii::CommandBuffer commandBuffer_ = nullptr;
    vk::raii::Semaphore imageAvailable_ = nullptr;
    vk::raii::Fence fence_ = nullptr;
};

} // namespace vr
