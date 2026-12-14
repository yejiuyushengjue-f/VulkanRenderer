#pragma once

#include "Core/VulkanCommon.hpp"

#include <functional>

namespace vr {

class VulkanContext;

struct QueueFamilies {
    uint32_t graphicsPresent = 0;
    uint32_t transfer = 0;
};

class VulkanDevice {
public:
    explicit VulkanDevice(const VulkanContext& context);

    VulkanDevice(const VulkanDevice&) = delete;
    VulkanDevice& operator=(const VulkanDevice&) = delete;

    [[nodiscard]] const vk::raii::PhysicalDevice& physical() const noexcept { return physicalDevice_; }
    [[nodiscard]] const vk::raii::Device& logical() const noexcept { return device_; }
    [[nodiscard]] vk::raii::Device& logical() noexcept { return device_; }
    [[nodiscard]] const vk::raii::Queue& graphicsQueue() const noexcept { return graphicsQueue_; }
    [[nodiscard]] vk::raii::Queue& graphicsQueue() noexcept { return graphicsQueue_; }
    [[nodiscard]] const vk::raii::Queue& transferQueue() const noexcept { return transferQueue_; }
    [[nodiscard]] const QueueFamilies& queueFamilies() const noexcept { return queueFamilies_; }
    [[nodiscard]] vk::SampleCountFlagBits msaaSamples() const noexcept { return msaaSamples_; }
    [[nodiscard]] const vk::PhysicalDeviceProperties& properties() const noexcept { return properties_; }

    void waitIdle() const;
    void immediateSubmit(const std::function<void(vk::raii::CommandBuffer&)>& recorder);

private:
    [[nodiscard]] bool suitable(const vk::raii::PhysicalDevice& candidate, vk::SurfaceKHR surface) const;
    [[nodiscard]] QueueFamilies findQueueFamilies(const vk::raii::PhysicalDevice& candidate, vk::SurfaceKHR surface) const;
    [[nodiscard]] vk::SampleCountFlagBits findMaxSampleCount() const;

    vk::raii::PhysicalDevice physicalDevice_ = nullptr;
    vk::raii::Device device_ = nullptr;
    vk::raii::Queue graphicsQueue_ = nullptr;
    vk::raii::Queue transferQueue_ = nullptr;
    vk::raii::CommandPool immediateCommandPool_ = nullptr;
    QueueFamilies queueFamilies_{};
    vk::SampleCountFlagBits msaaSamples_ = vk::SampleCountFlagBits::e1;
    vk::PhysicalDeviceProperties properties_{};
};

} // namespace vr

