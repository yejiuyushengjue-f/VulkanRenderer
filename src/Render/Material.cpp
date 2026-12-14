#include "Render/Material.hpp"

#include "Core/VulkanDevice.hpp"
#include "Resource/Texture.hpp"

#include <array>
#include <utility>

namespace vr {

Material::Material(VulkanDevice& device, vk::DescriptorSetLayout materialLayout, const Texture& texture)
{
    const std::array poolSizes{
        vk::DescriptorPoolSize{vk::DescriptorType::eCombinedImageSampler, 1},
    };
    descriptorPool_ = vk::raii::DescriptorPool(device.logical(), {
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = 1,
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    });
    auto sets = vk::raii::DescriptorSets(device.logical(), {
        .descriptorPool = *descriptorPool_,
        .descriptorSetCount = 1,
        .pSetLayouts = &materialLayout,
    });
    descriptorSet_ = std::move(sets.front());

    const vk::DescriptorImageInfo imageInfo{
        .sampler = texture.sampler(),
        .imageView = texture.imageView(),
        .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
    };
    const std::array writes{
        vk::WriteDescriptorSet{
            .dstSet = *descriptorSet_, .dstBinding = 0, .dstArrayElement = 0,
            .descriptorCount = 1, .descriptorType = vk::DescriptorType::eCombinedImageSampler,
            .pImageInfo = &imageInfo},
    };
    device.logical().updateDescriptorSets(writes, {});
}

} // namespace vr
