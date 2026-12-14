#pragma once

#include "Core/VulkanCommon.hpp"

namespace vr {

class Texture;
class VulkanDevice;

class Material {
public:
    Material(VulkanDevice& device, vk::DescriptorSetLayout materialLayout, const Texture& texture);

    Material(const Material&) = delete;
    Material& operator=(const Material&) = delete;

    [[nodiscard]] vk::DescriptorSet descriptorSet() const noexcept { return *descriptorSet_; }

private:
    vk::raii::DescriptorPool descriptorPool_ = nullptr;
    vk::raii::DescriptorSet descriptorSet_ = nullptr;
};

} // namespace vr
