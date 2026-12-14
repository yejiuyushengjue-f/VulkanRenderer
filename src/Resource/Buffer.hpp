#pragma once

#include "Core/VulkanCommon.hpp"

#include <span>

namespace vr {

class VulkanDevice;
class MemoryAllocator;

class Buffer {
public:
    Buffer() = default;
    Buffer(
        VulkanDevice& device,
        MemoryAllocator& allocator,
        vk::DeviceSize size,
        vk::BufferUsageFlags usage,
        vk::MemoryPropertyFlags memoryProperties);
    ~Buffer();

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;
    Buffer(Buffer&& other) noexcept;
    Buffer& operator=(Buffer&& other) noexcept;

    [[nodiscard]] vk::Buffer handle() const noexcept { return *buffer_; }
    [[nodiscard]] vk::DeviceSize size() const noexcept { return size_; }
    [[nodiscard]] void* map();
    void unmap();
    void write(const void* data, size_t byteCount, size_t offset = 0);
    void copyTo(Buffer& destination, vk::DeviceSize byteCount) const;

private:
    void releaseMapping() noexcept;

    VulkanDevice* device_ = nullptr;
    vk::DeviceSize size_ = 0;
    vk::raii::DeviceMemory memory_ = nullptr;
    vk::raii::Buffer buffer_ = nullptr;
    void* mapped_ = nullptr;
};

} // namespace vr
