#include "Core/VulkanContext.hpp"

#include "Core/Window.hpp"
#include "RendererConfig.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace vr {

namespace {
constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";
}

VulkanContext::VulkanContext(Window& window)
{
    std::vector<const char*> layers;
    if (validationEnabled()) {
        const auto available = context_.enumerateInstanceLayerProperties();
        const bool found = std::ranges::any_of(available, [](const vk::LayerProperties& layer) {
            return std::strcmp(layer.layerName, kValidationLayer) == 0;
        });
        require(found, "VK_LAYER_KHRONOS_validation is not installed");
        layers.push_back(kValidationLayer);
    }

    uint32_t extensionCount = 0;
    const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&extensionCount);
    require(glfwExtensions != nullptr, "GLFW did not provide Vulkan instance extensions");
    std::vector<const char*> extensions(glfwExtensions, glfwExtensions + extensionCount);
    if (validationEnabled()) {
        extensions.push_back(vk::EXTDebugUtilsExtensionName);
    }

    const vk::ApplicationInfo appInfo{
        .pApplicationName = config::applicationName.data(),
        .applicationVersion = VK_MAKE_API_VERSION(
            0,
            config::applicationVersionMajor,
            config::applicationVersionMinor,
            config::applicationVersionPatch),
        .pEngineName = config::applicationName.data(),
        .engineVersion = VK_MAKE_API_VERSION(
            0,
            config::applicationVersionMajor,
            config::applicationVersionMinor,
            config::applicationVersionPatch),
        .apiVersion = vk::ApiVersion13,
    };
    auto debugInfo = debugCreateInfo(this);
    const vk::InstanceCreateInfo createInfo{
        .pNext = validationEnabled() ? &debugInfo : nullptr,
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<uint32_t>(layers.size()),
        .ppEnabledLayerNames = layers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    instance_ = vk::raii::Instance(context_, createInfo);
    if (validationEnabled()) {
        debugMessenger_ = instance_.createDebugUtilsMessengerEXT(debugInfo);
    }

    VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(*instance_, window.handle(), nullptr, &rawSurface) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan window surface");
    }
    surface_ = vk::raii::SurfaceKHR(instance_, rawSurface);
}

vk::DebugUtilsMessengerCreateInfoEXT VulkanContext::debugCreateInfo(VulkanContext* owner)
{
    vk::DebugUtilsMessengerCreateInfoEXT createInfo{};
    createInfo.messageSeverity = vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
                                 vk::DebugUtilsMessageSeverityFlagBitsEXT::eError;
    createInfo.messageType = vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
                             vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
                             vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance;
    createInfo.pfnUserCallback = &VulkanContext::debugCallback;
    createInfo.pUserData = owner;
    return createInfo;
}

VKAPI_ATTR vk::Bool32 VKAPI_CALL VulkanContext::debugCallback(
    vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
    vk::DebugUtilsMessageTypeFlagsEXT type,
    const vk::DebugUtilsMessengerCallbackDataEXT* callbackData,
    void* userData)
{
    auto* owner = static_cast<VulkanContext*>(userData);
    if (owner) {
        if (severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError) {
            ++owner->errorCount_;
        } else if (severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning) {
            ++owner->warningCount_;
        }
    }
    std::cerr << "[Vulkan validation] type=" << vk::to_string(type)
              << " message=" << (callbackData && callbackData->pMessage ? callbackData->pMessage : "<null>") << '\n';
    return vk::False;
}

} // namespace vr
