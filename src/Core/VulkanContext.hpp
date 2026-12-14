#pragma once

#include "Core/VulkanCommon.hpp"

#include <atomic>

namespace vr {

class Window;

class VulkanContext {
public:
    explicit VulkanContext(Window& window);

    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;

    [[nodiscard]] const vk::raii::Instance& instance() const noexcept { return instance_; }
    [[nodiscard]] vk::SurfaceKHR surface() const noexcept { return *surface_; }
    [[nodiscard]] uint32_t validationWarningCount() const noexcept { return warningCount_; }
    [[nodiscard]] uint32_t validationErrorCount() const noexcept { return errorCount_; }
    [[nodiscard]] static constexpr bool validationEnabled() noexcept
    {
#ifdef NDEBUG
        return false;
#else
        return true;
#endif
    }

private:
    static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(
        vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
        vk::DebugUtilsMessageTypeFlagsEXT type,
        const vk::DebugUtilsMessengerCallbackDataEXT* callbackData,
        void* userData);
    static vk::DebugUtilsMessengerCreateInfoEXT debugCreateInfo(VulkanContext* owner);

    vk::raii::Context context_;
    vk::raii::Instance instance_ = nullptr;
    vk::raii::DebugUtilsMessengerEXT debugMessenger_ = nullptr;
    vk::raii::SurfaceKHR surface_ = nullptr;
    std::atomic_uint32_t warningCount_{0};
    std::atomic_uint32_t errorCount_{0};
};

} // namespace vr
