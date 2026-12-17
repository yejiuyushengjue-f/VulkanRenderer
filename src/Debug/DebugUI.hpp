#pragma once
#include "Core/FrameContext.hpp"
#include <array>

namespace vr {
class Camera;
class Window;
class VulkanContext;
class Swapchain;
struct DebugStats {
    unsigned main, shadow, instances;
    size_t objects, visible, meshes, textures, materials;
};

class DebugOverlay {
public:
    void init(const VulkanContext&, VulkanDevice&, const Swapchain&, vk::Format);
    void shutdown();
    void draw(vk::CommandBuffer);
private:
    VkFormat color_{};
    bool ready_ = false;
};

class DebugUI {
public:
    ~DebugUI();
    void init(Window&, const VulkanContext&, VulkanDevice&, const Swapchain&, vk::Format);
    void rebuild();
    void testToggle(unsigned frame);
    void update(float dt, DebugStats, Camera&, glm::vec3&, ShadowMode&, DebugSettings&);
    DebugOverlay overlay;
private:
    Window* window_ = nullptr;
    const VulkanContext* context_ = nullptr;
    VulkanDevice* device_ = nullptr;
    const Swapchain* chain_ = nullptr;
    vk::Format depth_{};
    bool visible_ = false;
    std::array<float, 120> history_{};
    int cursor_ = 0;
};
}
