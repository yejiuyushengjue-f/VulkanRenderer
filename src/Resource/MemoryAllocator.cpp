#include "Resource/MemoryAllocator.hpp"

#include "Core/VulkanDevice.hpp"

namespace vr {

uint32_t MemoryAllocator::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const
{
    const auto memory = device_->physical().getMemoryProperties();
    for (uint32_t index = 0; index < memory.memoryTypeCount; ++index) {
        if ((typeFilter & (uint32_t{1} << index)) != 0 &&
            (memory.memoryTypes[index].propertyFlags & properties) == properties) {
            return index;
        }
    }
    throw std::runtime_error("Failed to find a compatible Vulkan memory type");
}

vk::raii::DeviceMemory MemoryAllocator::allocate(
    const vk::MemoryRequirements& requirements,
    vk::MemoryPropertyFlags properties) const
{
    const vk::MemoryAllocateInfo allocation{
        .allocationSize = requirements.size,
        .memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, properties),
    };
    return vk::raii::DeviceMemory(device_->logical(), allocation);
}

} // namespace vr

