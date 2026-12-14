#pragma once

#include "Core/VulkanCommon.hpp"

namespace vr {

class VulkanDevice;

class ImageView {
public:
    ImageView() = default;
    ImageView(
        VulkanDevice& device,
        vk::Image image,
        vk::Format format,
        vk::ImageAspectFlags aspect,
        uint32_t mipLevels = 1);

    ImageView(const ImageView&) = delete;
    ImageView& operator=(const ImageView&) = delete;
    ImageView(ImageView&&) noexcept = default;
    ImageView& operator=(ImageView&&) noexcept = default;

    [[nodiscard]] vk::ImageView handle() const noexcept { return *view_; }

private:
    vk::raii::ImageView view_ = nullptr;
};

} // namespace vr
