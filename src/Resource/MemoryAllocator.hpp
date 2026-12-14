#pragma once

#include "Core/VulkanCommon.hpp"

namespace vr {

class VulkanDevice;

class MemoryAllocator {
public:
    explicit MemoryAllocator(VulkanDevice& device) : device_(&device) {}

    [[nodiscard]] uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const;
    [[nodiscard]] vk::raii::DeviceMemory allocate(
        const vk::MemoryRequirements& requirements,
        vk::MemoryPropertyFlags properties) const;

private:
    VulkanDevice* device_;
};

} // namespace vr

