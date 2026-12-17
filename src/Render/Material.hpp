#pragma once

#include "Resource/Buffer.hpp"
#include <glm/vec4.hpp>
#include <glm/vec3.hpp>
#include <array>

namespace vr {

class Texture;
class VulkanDevice;

enum class AlphaMode : uint32_t { Opaque, Mask, Blend };
enum Slot : size_t { BaseColor, Normal, MetallicRoughness, Occlusion, Emissive, SlotCount };

struct MaterialParameters {
    glm::vec4 baseColorFactor{1};
    glm::vec3 emissiveFactor{0};
    float metallicFactor{1}, roughnessFactor{1}, normalScale{1}, occlusionStrength{1};
    AlphaMode alphaMode{};
    float alphaCutoff{0.5f};
    bool doubleSided{}, pbr{};
    std::array<uint32_t, SlotCount> uv{};
    bool operator==(const MaterialParameters&) const = default;
};

struct MaterialDescription : MaterialParameters {
    std::array<const Texture*, SlotCount> textures{};
    bool operator==(const MaterialDescription&) const = default;
};

class Material {
public:
    Material(VulkanDevice& device, vk::DescriptorSetLayout materialLayout, const MaterialDescription& description);
    const MaterialDescription& description() const { return description_; }

    Material(const Material&) = delete;
    Material& operator=(const Material&) = delete;

    [[nodiscard]] vk::DescriptorSet descriptorSet() const noexcept { return *descriptorSet_; }

private:
    MaterialDescription description_;
    Buffer parameters_;
    vk::raii::DescriptorPool descriptorPool_ = nullptr;
    vk::raii::DescriptorSet descriptorSet_ = nullptr;
};

} // namespace vr
