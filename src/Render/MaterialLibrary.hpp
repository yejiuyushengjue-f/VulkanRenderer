#pragma once

#include "Core/VulkanCommon.hpp"
#include "Render/Material.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace vr {

class Texture;
class VulkanDevice;

class MaterialLibrary {
public:
    MaterialLibrary(VulkanDevice& device, vk::DescriptorSetLayout materialLayout)
        : device_(&device), materialLayout_(materialLayout) {}
    ~MaterialLibrary();

    MaterialLibrary(const MaterialLibrary&) = delete;
    MaterialLibrary& operator=(const MaterialLibrary&) = delete;

    [[nodiscard]] const Material& getOrCreate(const Texture& texture);
    const Material& getOrCreate(const MaterialDescription&);
    [[nodiscard]] size_t size() const noexcept { return materials_.size(); }

private:
    VulkanDevice* device_;
    vk::DescriptorSetLayout materialLayout_;
    std::vector<std::unique_ptr<Material>> materials_;
};

} // namespace vr
