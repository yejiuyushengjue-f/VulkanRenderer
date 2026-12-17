#include "Resource/Buffer.hpp"

#include "Core/VulkanDevice.hpp"
#include "Resource/MemoryAllocator.hpp"

#include <cstring>
#include <utility>

namespace vr {

Buffer::Buffer(
    VulkanDevice& device,
    MemoryAllocator& allocator,
    vk::DeviceSize size,
    vk::BufferUsageFlags usage,
    vk::MemoryPropertyFlags memoryProperties)
    : device_(&device), size_(size)
{
    require(size > 0, "Cannot create an empty Vulkan buffer");
    const vk::BufferCreateInfo createInfo{
        .size = size,
        .usage = usage,
        .sharingMode = vk::SharingMode::eExclusive,
    };
    buffer_ = vk::raii::Buffer(device.logical(), createInfo);
    memory_ = allocator.allocate(buffer_.getMemoryRequirements(), memoryProperties);
    buffer_.bindMemory(*memory_, 0);
}

Buffer::~Buffer() { releaseMapping(); }

Buffer::Buffer(Buffer&& other) noexcept
    : device_(std::exchange(other.device_, nullptr)),
      size_(std::exchange(other.size_, 0)),
      memory_(std::move(other.memory_)),
      buffer_(std::move(other.buffer_)),
      mapped_(std::exchange(other.mapped_, nullptr))
{
}

Buffer& Buffer::operator=(Buffer&& other) noexcept
{
    if (this != &other) {
        releaseMapping();
        buffer_ = std::move(other.buffer_);
        memory_ = std::move(other.memory_);
        device_ = std::exchange(other.device_, nullptr);
        size_ = std::exchange(other.size_, 0);
        mapped_ = std::exchange(other.mapped_, nullptr);
    }
    return *this;
}

void* Buffer::map()
{
    require(*memory_ != nullptr, "Cannot map an uninitialized buffer");
    if (!mapped_) {
        mapped_ = memory_.mapMemory(0, size_);
    }
    return mapped_;
}

void Buffer::unmap()
{
    if (mapped_) {
        memory_.unmapMemory();
        mapped_ = nullptr;
    }
}

void Buffer::write(const void* data, size_t byteCount, size_t offset)
{
    require(data != nullptr, "Cannot write null data to a buffer");
    if (offset > size_ || byteCount > static_cast<size_t>(size_ - offset)) {
        throw std::out_of_range("Buffer write exceeds allocation");
    }
    std::memcpy(static_cast<std::byte*>(map()) + offset, data, byteCount);
}

void Buffer::copyTo(Buffer& destination, vk::DeviceSize byteCount) const
{
    require(device_ && device_ == destination.device_, "Buffers must belong to the same Vulkan device");
    require(byteCount <= size_ && byteCount <= destination.size_, "Buffer copy exceeds allocation");
    device_->immediateSubmit([&](vk::raii::CommandBuffer& commandBuffer) {
        const vk::BufferCopy region{.size = byteCount};
        commandBuffer.copyBuffer(handle(), destination.handle(), region);
        // Publish the copied range to vertex and index fetches in subsequent draws.
        const vk::BufferMemoryBarrier2 ready{
            .srcStageMask = vk::PipelineStageFlagBits2::eTransfer,
            .srcAccessMask = vk::AccessFlagBits2::eTransferWrite,
            .dstStageMask = vk::PipelineStageFlagBits2::eVertexInput,
            .dstAccessMask = vk::AccessFlagBits2::eVertexAttributeRead | vk::AccessFlagBits2::eIndexRead,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .buffer = destination.handle(), .offset = 0, .size = byteCount};
        commandBuffer.pipelineBarrier2(vk::DependencyInfo{.bufferMemoryBarrierCount=1, .pBufferMemoryBarriers=&ready});
    });
}

void Buffer::releaseMapping() noexcept
{
    if (mapped_ && *memory_ != nullptr) {
        memory_.unmapMemory();
        mapped_ = nullptr;
    }
}

} // namespace vr
