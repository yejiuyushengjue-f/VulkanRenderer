#pragma once

#include "Core/VulkanCommon.hpp"

#include <filesystem>

namespace vr {

class VulkanDevice;

class Pipeline {
public:
    Pipeline(
        VulkanDevice& device,
        const std::filesystem::path& vertexShader,
        const std::filesystem::path& fragmentShader,
        vk::Format colorFormat,
        vk::Format depthFormat,
        vk::SampleCountFlagBits samples,
        bool instanceInput);

    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    void recreate(vk::Format colorFormat, vk::Format depthFormat, vk::SampleCountFlagBits samples);

    [[nodiscard]] vk::Pipeline handle() const noexcept { return *pipeline_; }
    [[nodiscard]] vk::PipelineLayout layout() const noexcept { return *layout_; }
    [[nodiscard]] vk::DescriptorSetLayout frameDescriptorSetLayout() const noexcept { return *frameDescriptorSetLayout_; }
    [[nodiscard]] vk::DescriptorSetLayout materialDescriptorSetLayout() const noexcept { return *materialDescriptorSetLayout_; }

    [[nodiscard]] vk::Pipeline shadow() const noexcept { return *shadow_; }
    vk::Pipeline blend() const { return *blend_; }
    [[nodiscard]] vk::Pipeline debug() const noexcept { return *debug_; }
    static constexpr vk::Format shadowFormat = vk::Format::eD32Sfloat;

private:
    enum class Kind { Main, Blend, Shadow, Debug };
    void createDescriptorLayouts();
    vk::raii::Pipeline createPipeline(Kind kind, vk::Format colorFormat, vk::Format depthFormat, vk::SampleCountFlagBits samples);
    [[nodiscard]] static std::vector<uint32_t> readSpirv(const std::filesystem::path& path);

    VulkanDevice* device_;
    std::filesystem::path vertexShader_;
    std::filesystem::path fragmentShader_;
    bool instanceInput_;
    vk::raii::DescriptorSetLayout frameDescriptorSetLayout_ = nullptr;
    vk::raii::DescriptorSetLayout materialDescriptorSetLayout_ = nullptr;
    vk::raii::PipelineLayout layout_ = nullptr;
    vk::raii::Pipeline pipeline_ = nullptr;
    vk::raii::Pipeline shadow_ = nullptr;
    vk::raii::Pipeline blend_ = nullptr;
    vk::raii::Pipeline debug_ = nullptr;
};

} // namespace vr
