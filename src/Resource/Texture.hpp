#pragma once

#include "Resource/Image.hpp"
#include "Resource/ImageView.hpp"
#include "Resource/MemoryAllocator.hpp"

#include <filesystem>

namespace vr {

class VulkanDevice;

class Texture {
public:
    Texture(VulkanDevice& device, const std::filesystem::path& path);

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    [[nodiscard]] vk::ImageView imageView() const noexcept { return view_.handle(); }
    [[nodiscard]] vk::Sampler sampler() const noexcept { return *sampler_; }
    [[nodiscard]] uint32_t mipLevels() const noexcept { return image_.mipLevels(); }

private:
    VulkanDevice* device_;
    MemoryAllocator allocator_;
    Image image_;
    ImageView view_;
    vk::raii::Sampler sampler_ = nullptr;
};

} // namespace vr

