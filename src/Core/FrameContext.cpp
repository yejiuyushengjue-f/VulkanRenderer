#include "Core/FrameContext.hpp"

#include "Core/VulkanDevice.hpp"

namespace vr {

FrameContext::FrameContext(VulkanDevice& device)
    : device_(&device), allocator_(device),
      cameraUniform_(device, allocator_, sizeof(CameraUniform), vk::BufferUsageFlagBits::eUniformBuffer,
                     vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)
{
    commandPool_ = vk::raii::CommandPool(device.logical(), {
        .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = device.queueFamilies().graphicsPresent,
    });
    const vk::CommandBufferAllocateInfo allocateInfo{
        .commandPool = *commandPool_,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1,
    };
    auto buffers = vk::raii::CommandBuffers(device.logical(), allocateInfo);
    commandBuffer_ = std::move(buffers.front());
    imageAvailable_ = vk::raii::Semaphore(device.logical(), vk::SemaphoreCreateInfo{});
    fence_ = vk::raii::Fence(device.logical(), {.flags = vk::FenceCreateFlagBits::eSignaled});
    static_cast<void>(cameraUniform_.map());
}

void FrameContext::writeCamera(const CameraUniform& uniform)
{
    cameraUniform_.write(&uniform, sizeof(uniform));
}

} // namespace vr
