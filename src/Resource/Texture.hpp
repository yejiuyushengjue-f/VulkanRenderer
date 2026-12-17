#pragma once

#include "Resource/Image.hpp"
#include "Resource/ImageView.hpp"
#include "Resource/MemoryAllocator.hpp"

#include <filesystem>
#include <span>

namespace vr {

class VulkanDevice;

struct Sampling {
    // glTF uses the numeric OpenGL sampler constants.
    int mag = 9729, min = 9987, u = 10497, v = 10497;
    bool operator==(const Sampling&) const = default;
};

class Texture {
public:
    Texture(VulkanDevice& device, const std::filesystem::path& path);

    Texture(VulkanDevice&, std::span<const std::byte>, bool srgb, Sampling, bool rawPixel = false);
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    [[nodiscard]] vk::ImageView imageView() const noexcept { return view_.handle(); }
    [[nodiscard]] vk::Sampler sampler() const noexcept { return *sampler_; }
    [[nodiscard]] uint32_t mipLevels() const noexcept { return image_.mipLevels(); }

private:
    void upload(VulkanDevice&, const void*, int, int, bool, Sampling, bool);
    VulkanDevice* device_;
    MemoryAllocator allocator_;
    Image image_;
    ImageView view_;
    vk::raii::Sampler sampler_ = nullptr;
};

} // namespace vr

