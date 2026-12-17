#include "Resource/Texture.hpp"

#include "Core/VulkanDevice.hpp"
#include "Resource/Buffer.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <climits>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace vr {

namespace {
vk::SamplerAddressMode address(int wrap)
{
    switch (wrap) {
    case 10497: return vk::SamplerAddressMode::eRepeat;
    case 33071: return vk::SamplerAddressMode::eClampToEdge;
    case 33648: return vk::SamplerAddressMode::eMirroredRepeat;
    default: throw std::runtime_error("Invalid glTF sampler wrap");
    }
}
}

Texture::Texture(VulkanDevice& device, const std::filesystem::path& path)
    : device_(&device), allocator_(device)
{
    int width = 0;
    int height = 0;
    int channels = 0;
    const std::string filename = path.string();
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> loadedPixels(nullptr, stbi_image_free);
    std::vector<stbi_uc> ppmPixels;
    const stbi_uc* pixels = nullptr;
    if (path.extension() == ".ppm") {
        std::ifstream input(path);
        std::string magic;
        int maximum = 0;
        if (!(input >> magic >> width >> height >> maximum) || magic != "P3" ||
            width <= 0 || height <= 0 || maximum <= 0 || maximum > 65535) {
            throw std::runtime_error("Failed to parse P3 texture header: " + filename);
        }
        const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
        if (pixelCount > std::numeric_limits<size_t>::max() / 4) {
            throw std::runtime_error("P3 texture is too large: " + filename);
        }
        ppmPixels.reserve(pixelCount * 4);
        for (size_t pixel = 0; pixel < pixelCount; ++pixel) {
            int red = 0;
            int green = 0;
            int blue = 0;
            if (!(input >> red >> green >> blue) || red < 0 || green < 0 || blue < 0 ||
                red > maximum || green > maximum || blue > maximum) {
                throw std::runtime_error("Failed to parse P3 texture pixels: " + filename);
            }
            ppmPixels.push_back(static_cast<stbi_uc>(red * 255 / maximum));
            ppmPixels.push_back(static_cast<stbi_uc>(green * 255 / maximum));
            ppmPixels.push_back(static_cast<stbi_uc>(blue * 255 / maximum));
            ppmPixels.push_back(255);
        }
        pixels = ppmPixels.data();
    } else {
        loadedPixels.reset(stbi_load(filename.c_str(), &width, &height, &channels, STBI_rgb_alpha));
        pixels = loadedPixels.get();
        if (!pixels || width <= 0 || height <= 0) {
            throw std::runtime_error("Failed to load texture: " + filename);
        }
    }
    upload(device, pixels, width, height, true, {}, true);
}

Texture::Texture(VulkanDevice& device, std::span<const std::byte> data, bool srgb, Sampling sampling, bool rawPixel)
    : device_(&device), allocator_(device)
{
    if (rawPixel && data.size() == 4) {
        upload(device, data.data(), 1, 1, srgb, sampling, false);
        return;
    }
    require(!data.empty() && data.size() <= INT_MAX, "Invalid glTF image size");
    int x, y, channels;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(data.data()), int(data.size()), &x, &y, &channels, 4),
        stbi_image_free);
    require(pixels != nullptr, "Cannot decode glTF image");
    upload(device, pixels.get(), x, y, srgb, sampling, false);
}

void Texture::upload(VulkanDevice& device, const void* pixels, int width, int height, bool srgb, Sampling s, bool legacy)
{
    const auto kTextureFormat = srgb ? vk::Format::eR8G8B8A8Srgb : vk::Format::eR8G8B8A8Unorm;
    const vk::DeviceSize byteCount = static_cast<vk::DeviceSize>(width) * static_cast<vk::DeviceSize>(height) * 4;
    const uint32_t mipLevels = s.min < 9984 ? 1 : static_cast<uint32_t>(std::floor(std::log2(std::max(width, height)))) + 1;

    Buffer staging(device, allocator_, byteCount, vk::BufferUsageFlagBits::eTransferSrc,
                   vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    staging.write(pixels, static_cast<size_t>(byteCount));

    image_ = Image(device, allocator_, {
        .width = static_cast<uint32_t>(width),
        .height = static_cast<uint32_t>(height),
        .mipLevels = mipLevels,
        .samples = vk::SampleCountFlagBits::e1,
        .format = kTextureFormat,
        .tiling = vk::ImageTiling::eOptimal,
        .usage = vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst |
                 vk::ImageUsageFlagBits::eSampled,
        .memoryProperties = vk::MemoryPropertyFlagBits::eDeviceLocal,
    });

    const auto formatProperties = device.physical().getFormatProperties(kTextureFormat);
    const auto needed = vk::FormatFeatureFlagBits::eSampledImageFilterLinear |
        vk::FormatFeatureFlagBits::eBlitSrc | vk::FormatFeatureFlagBits::eBlitDst;
    require((formatProperties.optimalTilingFeatures & needed) == needed,
            "Texture format does not support linear mipmap blits");

    device.immediateSubmit([&](vk::raii::CommandBuffer& commandBuffer) {
        Image::transition(commandBuffer, image_.handle(), vk::ImageLayout::eUndefined,
            vk::ImageLayout::eTransferDstOptimal, vk::PipelineStageFlagBits2::eTopOfPipe, {},
            vk::PipelineStageFlagBits2::eTransfer, vk::AccessFlagBits2::eTransferWrite,
            vk::ImageAspectFlagBits::eColor, 0, mipLevels);

        const vk::BufferImageCopy copyRegion{
            .bufferOffset = 0,
            .bufferRowLength = 0,
            .bufferImageHeight = 0,
            .imageSubresource = {
                .aspectMask = vk::ImageAspectFlagBits::eColor,
                .mipLevel = 0,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
            .imageOffset = {0, 0, 0},
            .imageExtent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1},
        };
        commandBuffer.copyBufferToImage(staging.handle(), image_.handle(), vk::ImageLayout::eTransferDstOptimal, copyRegion);

        int32_t mipWidth = width;
        int32_t mipHeight = height;
        for (uint32_t level = 1; level < mipLevels; ++level) {
            Image::transition(commandBuffer, image_.handle(), vk::ImageLayout::eTransferDstOptimal,
                vk::ImageLayout::eTransferSrcOptimal, vk::PipelineStageFlagBits2::eTransfer,
                vk::AccessFlagBits2::eTransferWrite, vk::PipelineStageFlagBits2::eTransfer,
                vk::AccessFlagBits2::eTransferRead, vk::ImageAspectFlagBits::eColor, level - 1, 1);
            const int32_t nextWidth = std::max(mipWidth / 2, 1);
            const int32_t nextHeight = std::max(mipHeight / 2, 1);
            const vk::ImageBlit blit{
                .srcSubresource = {vk::ImageAspectFlagBits::eColor, level - 1, 0, 1},
                .srcOffsets = std::array{vk::Offset3D{0, 0, 0}, vk::Offset3D{mipWidth, mipHeight, 1}},
                .dstSubresource = {vk::ImageAspectFlagBits::eColor, level, 0, 1},
                .dstOffsets = std::array{vk::Offset3D{0, 0, 0}, vk::Offset3D{nextWidth, nextHeight, 1}},
            };
            commandBuffer.blitImage(image_.handle(), vk::ImageLayout::eTransferSrcOptimal,
                image_.handle(), vk::ImageLayout::eTransferDstOptimal, blit, vk::Filter::eLinear);
            Image::transition(commandBuffer, image_.handle(), vk::ImageLayout::eTransferSrcOptimal,
                vk::ImageLayout::eShaderReadOnlyOptimal, vk::PipelineStageFlagBits2::eTransfer,
                vk::AccessFlagBits2::eTransferRead, vk::PipelineStageFlagBits2::eFragmentShader,
                vk::AccessFlagBits2::eShaderSampledRead, vk::ImageAspectFlagBits::eColor, level - 1, 1);
            mipWidth = nextWidth;
            mipHeight = nextHeight;
        }
        Image::transition(commandBuffer, image_.handle(), vk::ImageLayout::eTransferDstOptimal,
            vk::ImageLayout::eShaderReadOnlyOptimal, vk::PipelineStageFlagBits2::eTransfer,
            vk::AccessFlagBits2::eTransferWrite, vk::PipelineStageFlagBits2::eFragmentShader,
            vk::AccessFlagBits2::eShaderSampledRead, vk::ImageAspectFlagBits::eColor, mipLevels - 1, 1);
    });

    view_ = ImageView(device, image_.handle(), kTextureFormat, vk::ImageAspectFlagBits::eColor, mipLevels);
    const vk::SamplerCreateInfo samplerInfo{
        .magFilter = s.mag == 9728 ? vk::Filter::eNearest : vk::Filter::eLinear,
        .minFilter = s.min % 2 ? vk::Filter::eLinear : vk::Filter::eNearest,
        .mipmapMode = s.min >= 9986 ? vk::SamplerMipmapMode::eLinear : vk::SamplerMipmapMode::eNearest,
        .addressModeU = address(s.u),
        .addressModeV = address(s.v),
        .addressModeW = vk::SamplerAddressMode::eRepeat,
        .mipLodBias = 0.0F,
        .anisotropyEnable = legacy,
        .maxAnisotropy = device.properties().limits.maxSamplerAnisotropy,
        .compareEnable = vk::False,
        .compareOp = vk::CompareOp::eAlways,
        .minLod = 0.0F,
        .maxLod = static_cast<float>(mipLevels - 1),
        .borderColor = vk::BorderColor::eIntOpaqueBlack,
        .unnormalizedCoordinates = vk::False,
    };
    sampler_ = vk::raii::Sampler(device.logical(), samplerInfo);
}

} // namespace vr
