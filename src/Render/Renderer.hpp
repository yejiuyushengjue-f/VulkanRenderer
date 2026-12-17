#pragma once

#include "Core/FrameContext.hpp"
#if VR_DEBUG_UI
#include "Debug/DebugUI.hpp"
#endif
#include "Core/Swapchain.hpp"
#include "Render/Pipeline.hpp"
#include "Resource/Buffer.hpp"
#include "Resource/Image.hpp"
#include "Resource/ImageView.hpp"
#include "Resource/MemoryAllocator.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <span>

namespace vr {

class Camera;
class RenderObject;
class VulkanContext;
class VulkanDevice;
class Window;

struct BenchmarkSchedule {
    static constexpr uint32_t warmup = 20;
    static constexpr uint32_t block = warmup + 100;
    static constexpr uint32_t frames = 4 * 2 * block;
    static constexpr uint32_t round(uint32_t i) { return i / (2 * block) + 1; }
    static constexpr bool instanced(uint32_t i) { return (i / block) % 2 == round(i) % 2; }
};

struct DrawCounts {
    uint32_t main = 0;
    uint32_t shadow = 0;
    uint32_t instances = 0;
};

class Renderer {
public:
    void fitLight(glm::vec3 center, float radius) { lightCenter_=center; lightRadius_=radius; }
    Renderer(Window& window, const VulkanContext& context, VulkanDevice& device,
             std::array<float, 4> clearColor, bool instanceInput);

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    DebugSettings settings{};
#if VR_DEBUG_UI
    DebugUI ui;
    void startUI(Window& window, const VulkanContext& context);
#endif
    void beginBenchmark();
    void finishBenchmark(const std::filesystem::path& output);
    void prepareInstances(std::span<const glm::mat4> models);
    DrawCounts drawFrame(const Camera& camera, const glm::vec3& toSun, ShadowMode mode,
                         std::span<const RenderObject> objects, uint32_t batchSize = 0);
    [[nodiscard]] vk::DescriptorSetLayout materialDescriptorSetLayout() const noexcept
    {
        return pipeline_->materialDescriptorSetLayout();
    }
    [[nodiscard]] size_t frameDescriptorCount() const noexcept { return frameDescriptorSets_.size(); }
    [[nodiscard]] size_t swapchainImageCount() const noexcept { return swapchain_.imageCount(); }

private:
    glm::vec3 lightCenter_{0,0,3};
    float lightRadius_{};
    void createShadowMap();
    void recordShadow(vk::raii::CommandBuffer& cmd, uint32_t frameIndex, std::span<const RenderObject> objects);
    void drawObjects(vk::raii::CommandBuffer& cmd, std::span<const RenderObject> objects, bool mainPass);
    void drawInstances(vk::raii::CommandBuffer& cmd, const RenderObject& object, uint32_t batchSize);
    void createAttachments();
    void createFrameDescriptors();
    void recreateSwapchain();
    void recordCommands(vk::raii::CommandBuffer& commandBuffer, uint32_t imageIndex,
                        uint32_t frameIndex, ShadowMode mode, std::span<const RenderObject> objects,
                        uint32_t batchSize);
    [[nodiscard]] vk::Format findDepthFormat() const;

    Window* window_;
    VulkanDevice* device_;
    std::array<float, 4> clearColor_;
    Swapchain swapchain_;
    MemoryAllocator allocator_;
    const bool instanceInput_;
    Buffer instanceBuffer_;
    uint32_t instanceCount_ = 0;
    DrawCounts counts_;
    struct Measurement {
        DrawCounts draws{};
        uint64_t cpuTicks = 0;
        uint32_t batchSize = 0;
    };
    std::vector<Measurement> measurements_;
    uint32_t measurementIndex_ = 0;
    uint32_t timestampBits_ = 0;
    vk::raii::QueryPool timestamps_ = nullptr;
    std::vector<FrameContext> frames_;
    vk::Format depthFormat_ = vk::Format::eUndefined;
    std::unique_ptr<Image> colorImage_;
    std::unique_ptr<ImageView> colorView_;
    std::unique_ptr<Image> depthImage_;
    std::unique_ptr<ImageView> depthView_;
    std::unique_ptr<Image> shadowImage_;
    std::unique_ptr<ImageView> shadowView_;
    vk::raii::Sampler shadowSampler_ = nullptr;
    bool shadowInitialized_ = false;
    std::unique_ptr<Pipeline> pipeline_;
    vk::raii::DescriptorPool frameDescriptorPool_ = nullptr;
    std::vector<vk::raii::DescriptorSet> frameDescriptorSets_;
    uint32_t currentFrame_ = 0;
};

} // namespace vr
