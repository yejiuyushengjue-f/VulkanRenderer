#include "Core/Swapchain.hpp"

#include "Core/VulkanContext.hpp"
#include "Core/VulkanDevice.hpp"
#include "Core/Window.hpp"

#include <algorithm>
#include <limits>

namespace vr {

Swapchain::Swapchain(Window& window, const VulkanContext& context, VulkanDevice& device)
    : window_(&window), context_(&context), device_(&device)
{
    create();
}

void Swapchain::create(vk::SwapchainKHR oldSwapchain)
{
    const auto capabilities = device_->physical().getSurfaceCapabilitiesKHR(context_->surface());
    const auto formats = device_->physical().getSurfaceFormatsKHR(context_->surface());
    const auto presentModes = device_->physical().getSurfacePresentModesKHR(context_->surface());
    require(!formats.empty() && !presentModes.empty(), "Swapchain support became unavailable");
    surfaceFormat_ = chooseFormat(formats);
    extent_ = chooseExtent(capabilities);
    presentMode_ = choosePresentMode(presentModes);

    uint32_t imageCount = std::max(3U, capabilities.minImageCount);
    if (capabilities.maxImageCount > 0) {
        imageCount = std::min(imageCount, capabilities.maxImageCount);
    }
    vk::CompositeAlphaFlagBitsKHR compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
    if (!(capabilities.supportedCompositeAlpha & compositeAlpha)) {
        constexpr vk::CompositeAlphaFlagBitsKHR candidates[]{
            vk::CompositeAlphaFlagBitsKHR::ePreMultiplied,
            vk::CompositeAlphaFlagBitsKHR::ePostMultiplied,
            vk::CompositeAlphaFlagBitsKHR::eInherit,
        };
        for (auto candidate : candidates) {
            if (capabilities.supportedCompositeAlpha & candidate) {
                compositeAlpha = candidate;
                break;
            }
        }
    }

    const vk::SwapchainCreateInfoKHR createInfo{
        .flags = vk::SwapchainCreateFlagsKHR{0},
        .surface = context_->surface(),
        .minImageCount = imageCount,
        .imageFormat = surfaceFormat_.format,
        .imageColorSpace = surfaceFormat_.colorSpace,
        .imageExtent = extent_,
        .imageArrayLayers = 1,
        .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
        .imageSharingMode = vk::SharingMode::eExclusive,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = compositeAlpha,
        .presentMode = presentMode_,
        .clipped = vk::True,
        .oldSwapchain = oldSwapchain,
    };
    swapchain_ = vk::raii::SwapchainKHR(device_->logical(), createInfo);
    images_ = swapchain_.getImages();
    imageViews_.clear();
    imageViews_.reserve(images_.size());
    for (vk::Image image : images_) {
        imageViews_.emplace_back(*device_, image, surfaceFormat_.format, vk::ImageAspectFlagBits::eColor);
    }
    renderFinished_.clear();
    renderFinished_.reserve(images_.size());
    for (size_t i = 0; i < images_.size(); ++i) {
        renderFinished_.emplace_back(device_->logical(), vk::SemaphoreCreateInfo{});
    }
}

void Swapchain::recreate()
{
    vk::raii::SwapchainKHR old = std::move(swapchain_);
    imageViews_.clear();
    images_.clear();
    renderFinished_.clear();
    create(*old);
}

vk::ResultValue<uint32_t> Swapchain::acquire(vk::Semaphore imageAvailable) const
{
    return swapchain_.acquireNextImage(std::numeric_limits<uint64_t>::max(), imageAvailable, nullptr);
}

vk::Result Swapchain::present(const vk::raii::Queue& queue, uint32_t imageIndex) const
{
    const vk::Semaphore wait = renderFinished(imageIndex);
    const vk::SwapchainKHR chain = *swapchain_;
    const vk::PresentInfoKHR presentInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &wait,
        .swapchainCount = 1,
        .pSwapchains = &chain,
        .pImageIndices = &imageIndex,
    };
    return queue.presentKHR(presentInfo);
}

vk::SurfaceFormatKHR Swapchain::chooseFormat(const std::vector<vk::SurfaceFormatKHR>& formats)
{
    const auto preferred = std::ranges::find_if(formats, [](const vk::SurfaceFormatKHR& format) {
        return format.format == vk::Format::eB8G8R8A8Srgb &&
               format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear;
    });
    return preferred == formats.end() ? formats.front() : *preferred;
}

vk::PresentModeKHR Swapchain::choosePresentMode(const std::vector<vk::PresentModeKHR>& modes)
{
    return std::ranges::find(modes, vk::PresentModeKHR::eMailbox) != modes.end()
               ? vk::PresentModeKHR::eMailbox
               : vk::PresentModeKHR::eFifo;
}

vk::Extent2D Swapchain::chooseExtent(const vk::SurfaceCapabilitiesKHR& capabilities) const
{
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        return capabilities.currentExtent;
    }
    const auto [width, height] = window_->framebufferSize();
    return {
        std::clamp(static_cast<uint32_t>(width), capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
        std::clamp(static_cast<uint32_t>(height), capabilities.minImageExtent.height, capabilities.maxImageExtent.height),
    };
}

} // namespace vr
