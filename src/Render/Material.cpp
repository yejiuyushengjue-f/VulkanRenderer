#include "Render/Material.hpp"

#include "Core/VulkanDevice.hpp"
#include "Resource/Texture.hpp"

#include <array>
#include <utility>

namespace vr {

Material::Material(VulkanDevice& device, vk::DescriptorSetLayout materialLayout, const MaterialDescription& d)
    : description_(d)
{
    struct alignas(16) Uniform {
        glm::vec4 base, emissionMetal, factors;
        glm::uvec4 uv, flags;
    };
    static_assert(sizeof(Uniform) == 80 && offsetof(Uniform, flags) == 64);
    const Uniform params{d.baseColorFactor, {d.emissiveFactor, d.metallicFactor},
        {d.roughnessFactor, d.normalScale, d.occlusionStrength, d.alphaCutoff},
        {d.uv[0], d.uv[1], d.uv[2], d.uv[3]},
        {d.uv[4], uint32_t(d.alphaMode), d.doubleSided, d.pbr}};
    MemoryAllocator allocator(device);
    parameters_ = Buffer(device, allocator, sizeof(params), vk::BufferUsageFlagBits::eUniformBuffer,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    parameters_.write(&params, sizeof(params));
    const std::array poolSizes{
        vk::DescriptorPoolSize{vk::DescriptorType::eCombinedImageSampler, SlotCount},
        vk::DescriptorPoolSize{vk::DescriptorType::eUniformBuffer, 1},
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

    std::array<vk::DescriptorImageInfo, SlotCount> images{};
    std::array<vk::WriteDescriptorSet, SlotCount + 1> writes{};
    for (uint32_t i = 0; i < SlotCount; ++i) {
        auto& texture = *d.textures[i];
        images[i] = {texture.sampler(), texture.imageView(), vk::ImageLayout::eShaderReadOnlyOptimal};
        writes[i] = vk::WriteDescriptorSet{.dstSet=*descriptorSet_, .dstBinding=i, .descriptorCount=1,
            .descriptorType=vk::DescriptorType::eCombinedImageSampler, .pImageInfo=&images[i]};
    }
    const vk::DescriptorBufferInfo info{parameters_.handle(), 0, sizeof(params)};
    writes.back() = vk::WriteDescriptorSet{.dstSet=*descriptorSet_, .dstBinding=SlotCount, .descriptorCount=1,
        .descriptorType=vk::DescriptorType::eUniformBuffer, .pBufferInfo=&info};
    device.logical().updateDescriptorSets(writes, {});
}

} // namespace vr
