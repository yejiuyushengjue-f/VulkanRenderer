#include "Resource/ImageView.hpp"

#include "Core/VulkanDevice.hpp"

namespace vr {

ImageView::ImageView(
    VulkanDevice& device,
    vk::Image image,
    vk::Format format,
    vk::ImageAspectFlags aspect,
    uint32_t mipLevels)
{
    const vk::ImageViewCreateInfo createInfo{
        .image = image,
        .viewType = vk::ImageViewType::e2D,
        .format = format,
        .components = {
            vk::ComponentSwizzle::eIdentity,
            vk::ComponentSwizzle::eIdentity,
            vk::ComponentSwizzle::eIdentity,
            vk::ComponentSwizzle::eIdentity,
        },
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = 0,
            .levelCount = mipLevels,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
    };
    view_ = vk::raii::ImageView(device.logical(), createInfo);
}

} // namespace vr

