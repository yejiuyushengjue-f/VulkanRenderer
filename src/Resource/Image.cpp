#include "Resource/Image.hpp"

#include "Core/VulkanDevice.hpp"
#include "Resource/MemoryAllocator.hpp"

namespace vr {

Image::Image(VulkanDevice& device, MemoryAllocator& allocator, const ImageDescription& description)
    : description_(description)
{
    require(description.width > 0 && description.height > 0 && description.mipLevels > 0,
            "Invalid Vulkan image dimensions");
    const vk::ImageCreateInfo createInfo{
        .imageType = vk::ImageType::e2D,
        .format = description.format,
        .extent = {description.width, description.height, 1},
        .mipLevels = description.mipLevels,
        .arrayLayers = 1,
        .samples = description.samples,
        .tiling = description.tiling,
        .usage = description.usage,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined,
    };
    image_ = vk::raii::Image(device.logical(), createInfo);
    memory_ = allocator.allocate(image_.getMemoryRequirements(), description.memoryProperties);
    image_.bindMemory(*memory_, 0);
}

void Image::transition(
    vk::raii::CommandBuffer& commandBuffer,
    vk::Image image,
    vk::ImageLayout oldLayout,
    vk::ImageLayout newLayout,
    vk::PipelineStageFlags2 sourceStage,
    vk::AccessFlags2 sourceAccess,
    vk::PipelineStageFlags2 destinationStage,
    vk::AccessFlags2 destinationAccess,
    vk::ImageAspectFlags aspect,
    uint32_t baseMipLevel,
    uint32_t levelCount)
{
    const vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = sourceStage,
        .srcAccessMask = sourceAccess,
        .dstStageMask = destinationStage,
        .dstAccessMask = destinationAccess,
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {
            .aspectMask = aspect,
            .baseMipLevel = baseMipLevel,
            .levelCount = levelCount,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
    };
    const vk::DependencyInfo dependency{
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    commandBuffer.pipelineBarrier2(dependency);
}

} // namespace vr

