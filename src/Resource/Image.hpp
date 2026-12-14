#pragma once

#include "Core/VulkanCommon.hpp"

namespace vr {

class VulkanDevice;
class MemoryAllocator;

struct ImageDescription {
    uint32_t width = 1;
    uint32_t height = 1;
    uint32_t mipLevels = 1;
    vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1;
    vk::Format format = vk::Format::eUndefined;
    vk::ImageTiling tiling = vk::ImageTiling::eOptimal;
    vk::ImageUsageFlags usage{};
    vk::MemoryPropertyFlags memoryProperties = vk::MemoryPropertyFlagBits::eDeviceLocal;
};

class Image {
public:
    Image() = default;
    Image(VulkanDevice& device, MemoryAllocator& allocator, const ImageDescription& description);

    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    Image(Image&&) noexcept = default;
    Image& operator=(Image&&) noexcept = default;

    [[nodiscard]] vk::Image handle() const noexcept { return *image_; }
    [[nodiscard]] vk::Format format() const noexcept { return description_.format; }
    [[nodiscard]] uint32_t mipLevels() const noexcept { return description_.mipLevels; }
    [[nodiscard]] const ImageDescription& description() const noexcept { return description_; }

    static void transition(
        vk::raii::CommandBuffer& commandBuffer,
        vk::Image image,
        vk::ImageLayout oldLayout,
        vk::ImageLayout newLayout,
        vk::PipelineStageFlags2 sourceStage,
        vk::AccessFlags2 sourceAccess,
        vk::PipelineStageFlags2 destinationStage,
        vk::AccessFlags2 destinationAccess,
        vk::ImageAspectFlags aspect,
        uint32_t baseMipLevel = 0,
        uint32_t levelCount = 1);

private:
    ImageDescription description_{};
    vk::raii::DeviceMemory memory_ = nullptr;
    vk::raii::Image image_ = nullptr;
};

} // namespace vr
