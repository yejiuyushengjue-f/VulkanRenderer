#pragma once

#include "Core/VulkanCommon.hpp"
#include "Resource/ImageView.hpp"

#include <vector>

namespace vr {

class Window;
class VulkanContext;
class VulkanDevice;

class Swapchain {
public:
    Swapchain(Window& window, const VulkanContext& context, VulkanDevice& device);

    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;

    void recreate();
    [[nodiscard]] vk::ResultValue<uint32_t> acquire(vk::Semaphore imageAvailable) const;
    [[nodiscard]] vk::Result present(const vk::raii::Queue& queue, uint32_t imageIndex) const;

    [[nodiscard]] vk::SwapchainKHR handle() const noexcept { return *swapchain_; }
    [[nodiscard]] vk::Image image(uint32_t index) const { return images_.at(index); }
    [[nodiscard]] vk::ImageView imageView(uint32_t index) const { return imageViews_.at(index).handle(); }
    [[nodiscard]] vk::Semaphore renderFinished(uint32_t index) const { return *renderFinished_.at(index); }
    [[nodiscard]] size_t imageCount() const noexcept { return images_.size(); }
    [[nodiscard]] vk::Format format() const noexcept { return surfaceFormat_.format; }
    [[nodiscard]] vk::PresentModeKHR presentMode() const noexcept { return presentMode_; }
    [[nodiscard]] vk::Extent2D extent() const noexcept { return extent_; }

private:
    void create(vk::SwapchainKHR oldSwapchain = {});
    [[nodiscard]] static vk::SurfaceFormatKHR chooseFormat(const std::vector<vk::SurfaceFormatKHR>& formats);
    [[nodiscard]] static vk::PresentModeKHR choosePresentMode(const std::vector<vk::PresentModeKHR>& modes);
    [[nodiscard]] vk::Extent2D chooseExtent(const vk::SurfaceCapabilitiesKHR& capabilities) const;

    Window* window_;
    const VulkanContext* context_;
    VulkanDevice* device_;
    vk::raii::SwapchainKHR swapchain_ = nullptr;
    std::vector<vk::Image> images_;
    std::vector<ImageView> imageViews_;
    std::vector<vk::raii::Semaphore> renderFinished_;
    vk::SurfaceFormatKHR surfaceFormat_{};
    vk::Extent2D extent_{};
    vk::PresentModeKHR presentMode_{};
};

} // namespace vr
