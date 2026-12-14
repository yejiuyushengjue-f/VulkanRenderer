#include "Core/VulkanDevice.hpp"

#include "Core/VulkanContext.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <optional>
#include <set>
#include <vector>

namespace vr {

namespace {
constexpr std::array kDeviceExtensions{vk::KHRSwapchainExtensionName};

std::optional<uint32_t> graphicsPresentFamily(const vk::raii::PhysicalDevice& device, vk::SurfaceKHR surface)
{
    const auto families = device.getQueueFamilyProperties();
    for (uint32_t i = 0; i < families.size(); ++i) {
        if (families[i].queueCount > 0 && (families[i].queueFlags & vk::QueueFlagBits::eGraphics) &&
            device.getSurfaceSupportKHR(i, surface)) {
            return i;
        }
    }
    return std::nullopt;
}
}

VulkanDevice::VulkanDevice(const VulkanContext& context)
{
    auto devices = context.instance().enumeratePhysicalDevices();
    const auto found = std::ranges::find_if(devices, [&](const vk::raii::PhysicalDevice& candidate) {
        return suitable(candidate, context.surface());
    });
    require(found != devices.end(), "No suitable Vulkan 1.3 physical device found");
    physicalDevice_ = *found;
    properties_ = physicalDevice_.getProperties();
    queueFamilies_ = findQueueFamilies(physicalDevice_, context.surface());
    msaaSamples_ = findMaxSampleCount();

    std::vector<const char*> enabledExtensions(kDeviceExtensions.begin(), kDeviceExtensions.end());
    const auto availableExtensions = physicalDevice_.enumerateDeviceExtensionProperties();
    const bool supportsMutableSwapchain = std::ranges::any_of(
        availableExtensions, [](const vk::ExtensionProperties& extension) {
            return std::strcmp(extension.extensionName, vk::KHRSwapchainMutableFormatExtensionName) == 0;
        });
    if (supportsMutableSwapchain) {
        // Some capture/overlay layers request mutable swapchain images. Enabling the
        // optional extension keeps their injected create flags valid without changing
        // the renderer's own swapchain format policy.
        enabledExtensions.push_back(vk::KHRSwapchainMutableFormatExtensionName);
    }

    const std::set<uint32_t> uniqueFamilies{queueFamilies_.graphicsPresent, queueFamilies_.transfer};
    constexpr float priority = 1.0F;
    std::vector<vk::DeviceQueueCreateInfo> queueInfos;
    queueInfos.reserve(uniqueFamilies.size());
    for (uint32_t family : uniqueFamilies) {
        queueInfos.push_back({
            .queueFamilyIndex = family,
            .queueCount = 1,
            .pQueuePriorities = &priority,
        });
    }

    vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features> features{
        {.features = {.sampleRateShading = true, .samplerAnisotropy = true}},
        {.synchronization2 = true, .dynamicRendering = true},
    };
    const vk::DeviceCreateInfo createInfo{
        .pNext = &features.get<vk::PhysicalDeviceFeatures2>(),
        .queueCreateInfoCount = static_cast<uint32_t>(queueInfos.size()),
        .pQueueCreateInfos = queueInfos.data(),
        .enabledExtensionCount = static_cast<uint32_t>(enabledExtensions.size()),
        .ppEnabledExtensionNames = enabledExtensions.data(),
    };
    device_ = vk::raii::Device(physicalDevice_, createInfo);
    graphicsQueue_ = vk::raii::Queue(device_, queueFamilies_.graphicsPresent, 0);
    transferQueue_ = vk::raii::Queue(device_, queueFamilies_.transfer, 0);
    immediateCommandPool_ = vk::raii::CommandPool(device_, {
        .flags = vk::CommandPoolCreateFlagBits::eTransient,
        .queueFamilyIndex = queueFamilies_.graphicsPresent,
    });
}

bool VulkanDevice::suitable(const vk::raii::PhysicalDevice& candidate, vk::SurfaceKHR surface) const
{
    if (candidate.getProperties().apiVersion < vk::ApiVersion13 || !graphicsPresentFamily(candidate, surface)) {
        return false;
    }
    const auto extensions = candidate.enumerateDeviceExtensionProperties();
    for (const char* required : kDeviceExtensions) {
        if (std::ranges::none_of(extensions, [&](const vk::ExtensionProperties& extension) {
                return std::strcmp(extension.extensionName, required) == 0;
            })) {
            return false;
        }
    }
    if (candidate.getSurfaceFormatsKHR(surface).empty() || candidate.getSurfacePresentModesKHR(surface).empty()) {
        return false;
    }
    const auto features = candidate.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features>();
    return features.get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy &&
           features.get<vk::PhysicalDeviceFeatures2>().features.sampleRateShading &&
           features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
           features.get<vk::PhysicalDeviceVulkan13Features>().synchronization2;
}

QueueFamilies VulkanDevice::findQueueFamilies(const vk::raii::PhysicalDevice& candidate, vk::SurfaceKHR surface) const
{
    const uint32_t graphics = graphicsPresentFamily(candidate, surface).value();
    const auto families = candidate.getQueueFamilyProperties();
    uint32_t transfer = graphics;
    for (uint32_t i = 0; i < families.size(); ++i) {
        if (families[i].queueCount > 0 && (families[i].queueFlags & vk::QueueFlagBits::eTransfer) &&
            !(families[i].queueFlags & vk::QueueFlagBits::eGraphics)) {
            transfer = i;
            if (!(families[i].queueFlags & vk::QueueFlagBits::eCompute)) {
                break;
            }
        }
    }
    return {graphics, transfer};
}

vk::SampleCountFlagBits VulkanDevice::findMaxSampleCount() const
{
    const auto limits = properties_.limits.framebufferColorSampleCounts & properties_.limits.framebufferDepthSampleCounts;
    constexpr std::array candidates{
        vk::SampleCountFlagBits::e64, vk::SampleCountFlagBits::e32, vk::SampleCountFlagBits::e16,
        vk::SampleCountFlagBits::e8, vk::SampleCountFlagBits::e4, vk::SampleCountFlagBits::e2,
        vk::SampleCountFlagBits::e1,
    };
    const auto found = std::ranges::find_if(candidates, [&](auto sample) { return static_cast<bool>(limits & sample); });
    return found == candidates.end() ? vk::SampleCountFlagBits::e1 : *found;
}

void VulkanDevice::waitIdle() const { device_.waitIdle(); }

void VulkanDevice::immediateSubmit(const std::function<void(vk::raii::CommandBuffer&)>& recorder)
{
    const vk::CommandBufferAllocateInfo allocateInfo{
        .commandPool = *immediateCommandPool_,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1,
    };
    auto buffers = vk::raii::CommandBuffers(device_, allocateInfo);
    auto& commandBuffer = buffers.front();
    commandBuffer.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    recorder(commandBuffer);
    commandBuffer.end();

    const vk::CommandBufferSubmitInfo commandInfo{.commandBuffer = *commandBuffer, .deviceMask = 1};
    const vk::SubmitInfo2 submitInfo{.commandBufferInfoCount = 1, .pCommandBufferInfos = &commandInfo};
    const vk::raii::Fence fence(device_, vk::FenceCreateInfo{});
    graphicsQueue_.submit2(submitInfo, *fence);
    const auto result = device_.waitForFences(*fence, vk::True, std::numeric_limits<uint64_t>::max());
    require(result == vk::Result::eSuccess, "Immediate Vulkan submission failed");
}

} // namespace vr
