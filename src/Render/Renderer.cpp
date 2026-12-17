#include "Render/Renderer.hpp"

#include "Core/VulkanContext.hpp"
#include "Core/VulkanDevice.hpp"
#include "Core/RuntimePaths.hpp"
#include "Core/Window.hpp"
#include "RendererConfig.hpp"
#include "Render/Material.hpp"
#include "Resource/Mesh.hpp"
#include "Scene/Camera.hpp"
#include "Scene/RenderObject.hpp"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <limits>

namespace vr {
namespace {
constexpr uint32_t shadowSize = 2048;
constexpr auto shadowUsage = vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eSampled;

glm::mat4 lightMatrix(const glm::vec3& toSun, glm::vec3 center, float radius)
{
    if (radius > 0) {
        float r = 1.05f*radius;
        auto proj = glm::orthoRH_ZO(-r,r,-r,r,r,3*r);
        proj[1][1] *= -1;
        return proj * glm::lookAtRH(center+2*r*toSun,center,glm::vec3(0,0,1));
    }
    const auto view = glm::lookAtRH(center + 41.0F * toSun, center, glm::vec3{0, 0, 1});
    auto projection = glm::orthoRH_ZO(-24.0F, 24.0F, -24.0F, 24.0F, 1.0F, 81.0F);
    projection[1][1] *= -1.0F;
    return projection * view;
}
} // namespace

Renderer::Renderer(Window& window, const VulkanContext& context, VulkanDevice& device,
                   std::array<float, 4> clearColor, bool instanceInput)
    : window_(&window), device_(&device), clearColor_(clearColor),
      swapchain_(window, context, device), allocator_(device), instanceInput_(instanceInput)
{
    frames_.reserve(kFramesInFlight);
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        frames_.emplace_back(device);
    }
    depthFormat_ = findDepthFormat();
    createAttachments();
    createShadowMap();
    pipeline_ = std::make_unique<Pipeline>(
        device,
        runtimeFile(instanceInput ? config::instanceVertexPath : config::vertexShaderPath),
        runtimeFile(instanceInput ? config::instanceFragmentPath : config::fragmentShaderPath),
        swapchain_.format(),
        depthFormat_,
        device.msaaSamples(), instanceInput);
    createFrameDescriptors();
}

void Renderer::createShadowMap()
{
    const auto gpu = device_->physical().getFormatProperties(Pipeline::shadowFormat);
    const auto features = vk::FormatFeatureFlagBits::eDepthStencilAttachment | vk::FormatFeatureFlagBits::eSampledImage;
    require((gpu.optimalTilingFeatures & features) == features, "Shadow map requires sampleable D32 depth");
    const auto limits = device_->physical().getImageFormatProperties(Pipeline::shadowFormat,
        vk::ImageType::e2D, vk::ImageTiling::eOptimal, shadowUsage, {});
    require(limits.maxExtent.width >= shadowSize && limits.maxExtent.height >= shadowSize &&
            bool(limits.sampleCounts & vk::SampleCountFlagBits::e1), "Unsupported shadow map extent or sample count");
    shadowImage_ = std::make_unique<Image>(*device_, allocator_, ImageDescription{
        .width = shadowSize, .height = shadowSize, .format = Pipeline::shadowFormat, .usage = shadowUsage});
    shadowView_ = std::make_unique<ImageView>(*device_, shadowImage_->handle(), Pipeline::shadowFormat,
                                              vk::ImageAspectFlagBits::eDepth);
    shadowSampler_ = vk::raii::Sampler(device_->logical(), {
        .magFilter = vk::Filter::eNearest, .minFilter = vk::Filter::eNearest,
        .mipmapMode = vk::SamplerMipmapMode::eNearest,
        .addressModeU = vk::SamplerAddressMode::eClampToBorder,
        .addressModeV = vk::SamplerAddressMode::eClampToBorder,
        .addressModeW = vk::SamplerAddressMode::eClampToBorder,
        .borderColor = vk::BorderColor::eFloatOpaqueWhite,
    });
}

void Renderer::createFrameDescriptors()
{
    const auto count = static_cast<uint32_t>(frames_.size());
    const std::array sizes{
        vk::DescriptorPoolSize{vk::DescriptorType::eUniformBuffer, count},
        vk::DescriptorPoolSize{vk::DescriptorType::eCombinedImageSampler, count}};
    frameDescriptorPool_ = vk::raii::DescriptorPool(device_->logical(), {
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = static_cast<uint32_t>(frames_.size()),
        .poolSizeCount = static_cast<uint32_t>(sizes.size()),
        .pPoolSizes = sizes.data(),
    });
    std::vector<vk::DescriptorSetLayout> layouts(
        frames_.size(), pipeline_->frameDescriptorSetLayout());
    frameDescriptorSets_ = vk::raii::DescriptorSets(device_->logical(), {
        .descriptorPool = *frameDescriptorPool_,
        .descriptorSetCount = static_cast<uint32_t>(layouts.size()),
        .pSetLayouts = layouts.data(),
    });
    for (uint32_t index = 0; index < frames_.size(); ++index) {
        const vk::DescriptorBufferInfo bufferInfo{
            .buffer = frames_[index].uniformBuffer(),
            .offset = 0,
            .range = sizeof(CameraUniform),
        };
        const vk::WriteDescriptorSet write{
            .dstSet = *frameDescriptorSets_[index],
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = vk::DescriptorType::eUniformBuffer,
            .pBufferInfo = &bufferInfo,
        };
        const vk::DescriptorImageInfo shadowInfo{
            .sampler = *shadowSampler_, .imageView = shadowView_->handle(),
            .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal};
        const vk::WriteDescriptorSet shadowWrite{
            .dstSet = *frameDescriptorSets_[index], .dstBinding = 1, .descriptorCount = 1,
            .descriptorType = vk::DescriptorType::eCombinedImageSampler, .pImageInfo = &shadowInfo};
        device_->logical().updateDescriptorSets(std::array{write, shadowWrite}, {});
    }
}

void Renderer::createAttachments()
{
    colorView_.reset();
    colorImage_.reset();
    depthView_.reset();
    depthImage_.reset();
    const auto extent = swapchain_.extent();
    if (device_->msaaSamples() != vk::SampleCountFlagBits::e1) {
        colorImage_ = std::make_unique<Image>(*device_, allocator_, ImageDescription{
            .width = extent.width,
            .height = extent.height,
            .mipLevels = 1,
            .samples = device_->msaaSamples(),
            .format = swapchain_.format(),
            .tiling = vk::ImageTiling::eOptimal,
            .usage = vk::ImageUsageFlagBits::eTransientAttachment | vk::ImageUsageFlagBits::eColorAttachment,
            .memoryProperties = vk::MemoryPropertyFlagBits::eDeviceLocal,
        });
        colorView_ = std::make_unique<ImageView>(*device_, colorImage_->handle(), swapchain_.format(),
                                                 vk::ImageAspectFlagBits::eColor);
    }
    depthImage_ = std::make_unique<Image>(*device_, allocator_, ImageDescription{
        .width = extent.width,
        .height = extent.height,
        .mipLevels = 1,
        .samples = device_->msaaSamples(),
        .format = depthFormat_,
        .tiling = vk::ImageTiling::eOptimal,
        .usage = vk::ImageUsageFlagBits::eDepthStencilAttachment,
        .memoryProperties = vk::MemoryPropertyFlagBits::eDeviceLocal,
    });
    depthView_ = std::make_unique<ImageView>(*device_, depthImage_->handle(), depthFormat_,
                                             vk::ImageAspectFlagBits::eDepth);
}

void Renderer::prepareInstances(std::span<const glm::mat4> models)
{
    require(instanceInput_ && instanceCount_ == 0 && !models.empty() &&
            models.size() <= std::numeric_limits<uint32_t>::max(), "Invalid immutable instance batch");
    // One coherent write before any submission. All in-flight frames only read this buffer.
    instanceBuffer_ = Buffer(*device_, allocator_, models.size_bytes(), vk::BufferUsageFlagBits::eVertexBuffer,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    instanceBuffer_.write(models.data(), models.size_bytes());
    instanceCount_ = static_cast<uint32_t>(models.size());
}

DrawCounts Renderer::drawFrame(const Camera& camera, const glm::vec3& toSun, ShadowMode mode,
                               std::span<const RenderObject> objects, uint32_t batchSize)
{
    if (instanceInput_) {
        require(mode == ShadowMode::Off && objects.size() == 1 && instanceCount_ > 0 &&
                (batchSize == 1 || batchSize == instanceCount_), "Invalid instance comparison draw");
    }
    require(measurements_.empty() || measurementIndex_ < measurements_.size(), "Benchmark overflow");
    counts_ = {};
    FrameContext& frame = frames_.at(currentFrame_);
    const auto waitResult = device_->logical().waitForFences(frame.fence(), vk::True,
                                                              std::numeric_limits<uint64_t>::max());
    require(waitResult == vk::Result::eSuccess, "Failed waiting for frame fence");
    const auto acquired = swapchain_.acquire(frame.imageAvailable());
    if (acquired.result == vk::Result::eErrorOutOfDateKHR) {
        require(!instanceInput_, "Swapchain changed during instance comparison");
        recreateSwapchain();
        return {};
    }
    if (acquired.result != vk::Result::eSuccess && acquired.result != vk::Result::eSuboptimalKHR) {
        throw std::runtime_error("Failed to acquire a swapchain image");
    }
    const uint32_t imageIndex = acquired.value;
    const auto extent = swapchain_.extent();
    frame.writeCamera({
        .view = camera.viewMatrix(),
        .projection = camera.projectionMatrix(static_cast<float>(extent.width) / static_cast<float>(extent.height)),
        .toSun = glm::vec4{toSun, 0.0F},
        .lightVP = lightMatrix(toSun, lightCenter_, lightRadius_),
        .shadowMode = mode,
        .debug = settings,
    });

    auto& commandBuffer = frame.commandBuffer();
    commandBuffer.reset();
    recordCommands(commandBuffer, imageIndex, currentFrame_, mode, objects, batchSize);

    const vk::SemaphoreSubmitInfo waitSemaphore{
        .semaphore = frame.imageAvailable(),
        .value = 0,
        .stageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        .deviceIndex = 0,
    };
    const vk::CommandBufferSubmitInfo commandInfo{.commandBuffer = *commandBuffer, .deviceMask = 1};
    const vk::SemaphoreSubmitInfo signalSemaphore{
        .semaphore = swapchain_.renderFinished(imageIndex),
        .value = 0,
        .stageMask = vk::PipelineStageFlagBits2::eAllCommands,
        .deviceIndex = 0,
    };
    const vk::SubmitInfo2 submitInfo{
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &waitSemaphore,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &commandInfo,
        .signalSemaphoreInfoCount = 1,
        .pSignalSemaphoreInfos = &signalSemaphore,
    };
    device_->logical().resetFences(frame.fence());
    device_->graphicsQueue().submit2(submitInfo, frame.fence());
    if (!instanceInput_) shadowInitialized_ = true;
    if (!measurements_.empty()) {
        auto& sample = measurements_[measurementIndex_++];
        sample.draws = counts_;
        sample.batchSize = batchSize;
    }

    const vk::Result presentResult = swapchain_.present(device_->graphicsQueue(), imageIndex);
    const bool resized = window_->consumeFramebufferResized();
    if (instanceInput_) {
        require(!resized && presentResult == vk::Result::eSuccess && acquired.result == vk::Result::eSuccess,
                "Presentation changed during instance comparison");
    }
    if (presentResult == vk::Result::eErrorOutOfDateKHR || presentResult == vk::Result::eSuboptimalKHR || resized) {
        recreateSwapchain();
    } else if (presentResult != vk::Result::eSuccess) {
        throw std::runtime_error("Failed to present a swapchain image");
    }
    currentFrame_ = (currentFrame_ + 1) % kFramesInFlight;
    return counts_;
}

void Renderer::drawObjects(vk::raii::CommandBuffer& commandBuffer, std::span<const RenderObject> objects,
                           bool mainPass)
{
    bool blending = false;
    for (const RenderObject& object : objects) {
        require(object.mesh && object.material, "RenderObject has null Mesh or Material");
        const auto& mat = object.material->description();
        if (mat.alphaMode == AlphaMode::Blend) {
            if (!mainPass) continue;
            if (!blending) commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline_->blend());
            blending = true;
        }
        commandBuffer.setCullMode(mat.doubleSided || (!mainPass && !mat.pbr)
            ? vk::CullModeFlagBits::eNone : vk::CullModeFlagBits::eBack);
        commandBuffer.setFrontFace(glm::determinant(glm::mat3(object.model)) < 0
            ? vk::FrontFace::eClockwise : vk::FrontFace::eCounterClockwise);
        const std::array vertexBuffers{object.mesh->vertexBuffer()};
        constexpr std::array<vk::DeviceSize, 1> offsets{0};
        commandBuffer.bindVertexBuffers(0, vertexBuffers, offsets);
        commandBuffer.bindIndexBuffer(object.mesh->indexBuffer(), 0, vk::IndexType::eUint32);
        {
            const std::array materialSet{object.material->descriptorSet()};
            commandBuffer.bindDescriptorSets(
                vk::PipelineBindPoint::eGraphics, pipeline_->layout(), 1, materialSet, {});
        }
        const std::array pushData{object.model};
        commandBuffer.pushConstants<glm::mat4>(pipeline_->layout(), vk::ShaderStageFlagBits::eVertex, 0, pushData);
        commandBuffer.drawIndexed(object.count, 1, object.first, 0, 0);
        if (mainPass) {
            ++counts_.main;
            ++counts_.instances;
        } else {
            ++counts_.shadow;
        }
    }
}

void Renderer::drawInstances(vk::raii::CommandBuffer& cmd, const RenderObject& object, uint32_t batchSize)
{
    require(object.mesh && object.material, "Missing instance mesh or material");
    const std::array buffers{object.mesh->vertexBuffer(), instanceBuffer_.handle()};
    constexpr std::array<vk::DeviceSize, 2> offsets{0, 0};
    cmd.bindVertexBuffers(0, buffers, offsets);
    cmd.bindIndexBuffer(object.mesh->indexBuffer(), 0, vk::IndexType::eUint32);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipeline_->layout(), 1,
                           std::array{object.material->descriptorSet()}, {});
    // Both paths bind once. Only the number of instances consumed per command changes.
    for (uint32_t first = 0; first < instanceCount_; first += batchSize) {
        cmd.drawIndexed(object.mesh->indexCount(), batchSize, 0, 0, first);
        ++counts_.main;
        counts_.instances += batchSize;
    }
}

void Renderer::recordShadow(vk::raii::CommandBuffer& cmd, uint32_t frameIndex, std::span<const RenderObject> objects)
{
    using Stage = vk::PipelineStageFlagBits2;
    using Access = vk::AccessFlagBits2;
    using Layout = vk::ImageLayout;
    constexpr auto tests = Stage::eEarlyFragmentTests | Stage::eLateFragmentTests;
    constexpr auto writes = Access::eDepthStencilAttachmentWrite;
    // One image on the graphics queue: finish previous sampling and stores before clearing.
    Image::transition(cmd, shadowImage_->handle(),
        shadowInitialized_ ? Layout::eShaderReadOnlyOptimal : Layout::eUndefined, Layout::eDepthAttachmentOptimal,
        shadowInitialized_ ? tests | Stage::eFragmentShader : vk::PipelineStageFlags2{},
        shadowInitialized_ ? writes | Access::eShaderSampledRead : vk::AccessFlags2{},
        tests, writes | Access::eDepthStencilAttachmentRead, vk::ImageAspectFlagBits::eDepth);
    vk::ClearValue clear;
    clear.depthStencil = vk::ClearDepthStencilValue{1.0F, 0};
    const vk::RenderingAttachmentInfo depth{
        .imageView = shadowView_->handle(), .imageLayout = Layout::eDepthAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear, .storeOp = vk::AttachmentStoreOp::eStore, .clearValue = clear};
    constexpr vk::Rect2D area{{0, 0}, {shadowSize, shadowSize}};
    cmd.beginRendering({.renderArea = area, .layerCount = 1, .pDepthAttachment = &depth});
    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline_->shadow());
    cmd.setViewport(0, vk::Viewport{0, 0, shadowSize, shadowSize, 0, 1});
    cmd.setScissor(0, area);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipeline_->layout(), 0,
                           std::array{*frameDescriptorSets_.at(frameIndex)}, {});
    drawObjects(cmd, objects, false);
    cmd.endRendering();
    Image::transition(cmd, shadowImage_->handle(), Layout::eDepthAttachmentOptimal, Layout::eShaderReadOnlyOptimal,
        tests, writes, Stage::eFragmentShader, Access::eShaderSampledRead, vk::ImageAspectFlagBits::eDepth);
}

void Renderer::recordCommands(vk::raii::CommandBuffer& commandBuffer, uint32_t imageIndex,
                              uint32_t frameIndex, ShadowMode mode, std::span<const RenderObject> objects,
                              uint32_t batchSize)
{
    commandBuffer.begin({});
    const uint32_t query = measurementIndex_ * 2;
    if (timestampBits_) {
        // Unique slots per submission, never recycled with frameIndex.
        commandBuffer.resetQueryPool(*timestamps_, query, 2);
    }
    if (!instanceInput_) {
        recordShadow(commandBuffer, frameIndex, objects);
    }
    const vk::Image swapImage = swapchain_.image(imageIndex);
    Image::transition(commandBuffer, swapImage, vk::ImageLayout::eUndefined,
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::PipelineStageFlagBits2::eColorAttachmentOutput, {},
        vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
        vk::ImageAspectFlagBits::eColor);
    const bool multisampling = device_->msaaSamples() != vk::SampleCountFlagBits::e1;
    if (multisampling) {
        Image::transition(commandBuffer, colorImage_->handle(), vk::ImageLayout::eUndefined,
            vk::ImageLayout::eColorAttachmentOptimal,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::ImageAspectFlagBits::eColor);
    }
    Image::transition(commandBuffer, depthImage_->handle(), vk::ImageLayout::eUndefined,
        vk::ImageLayout::eDepthAttachmentOptimal,
        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
        vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
        vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
        vk::ImageAspectFlagBits::eDepth);

    vk::ClearValue clearColor;
    clearColor.color = vk::ClearColorValue{clearColor_};
    vk::ClearValue clearDepth;
    clearDepth.depthStencil = vk::ClearDepthStencilValue{1.0F, 0};
    const vk::RenderingAttachmentInfo colorAttachment{
        .imageView = multisampling ? colorView_->handle() : swapchain_.imageView(imageIndex),
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .resolveMode = multisampling ? vk::ResolveModeFlagBits::eAverage : vk::ResolveModeFlagBits::eNone,
        .resolveImageView = multisampling ? swapchain_.imageView(imageIndex) : vk::ImageView{},
        .resolveImageLayout = multisampling ? vk::ImageLayout::eColorAttachmentOptimal : vk::ImageLayout::eUndefined,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = multisampling ? vk::AttachmentStoreOp::eDontCare : vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor,
    };
    const vk::RenderingAttachmentInfo depthAttachment{
        .imageView = depthView_->handle(),
        .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
        .resolveMode = vk::ResolveModeFlagBits::eNone,
        .resolveImageLayout = vk::ImageLayout::eUndefined,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eDontCare,
        .clearValue = clearDepth,
    };
    const vk::RenderingInfo renderingInfo{
        .renderArea = {.offset = {0, 0}, .extent = swapchain_.extent()},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
        .pDepthAttachment = &depthAttachment,
    };
    if (timestampBits_) {
        commandBuffer.writeTimestamp2(vk::PipelineStageFlagBits2::eTopOfPipe, *timestamps_, query);
    }
    commandBuffer.beginRendering(renderingInfo);
    const bool debug = mode == ShadowMode::Depth || settings.view == 5;
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, debug ? pipeline_->debug() : pipeline_->handle());
    const auto extent = swapchain_.extent();
    const vk::Viewport viewport{0.0F, 0.0F, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0F, 1.0F};
    const vk::Rect2D scissor{{0, 0}, extent};
    commandBuffer.setViewport(0, viewport);
    commandBuffer.setScissor(0, scissor);
    const std::array frameSet{*frameDescriptorSets_.at(frameIndex)};
    commandBuffer.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics, pipeline_->layout(), 0, frameSet, {});

    if (debug) {
        const auto side = std::min(extent.width, extent.height);
        commandBuffer.setViewport(0, vk::Viewport{0.5F * (extent.width - side), 0.5F * (extent.height - side),
            static_cast<float>(side), static_cast<float>(side), 0.0F, 1.0F});
        commandBuffer.draw(3, 1, 0, 0);
        ++counts_.main;
    } else if (instanceInput_) {
        if (measurements_.empty()) {
            drawInstances(commandBuffer, objects.front(), batchSize);
        } else {
            const auto start = glfwGetTimerValue();
            drawInstances(commandBuffer, objects.front(), batchSize);
            const auto stop = glfwGetTimerValue();
            measurements_[measurementIndex_].cpuTicks = stop - start;
        }
    } else {
        drawObjects(commandBuffer, objects, true);
    }
#if VR_DEBUG_UI
    ui.overlay.draw(*commandBuffer);
#endif
    commandBuffer.endRendering();
    if (timestampBits_) {
        commandBuffer.writeTimestamp2(vk::PipelineStageFlagBits2::eBottomOfPipe, *timestamps_, query + 1);
    }
    Image::transition(commandBuffer, swapImage, vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
        vk::PipelineStageFlagBits2::eBottomOfPipe, {}, vk::ImageAspectFlagBits::eColor);
    commandBuffer.end();
}

#if VR_DEBUG_UI
void Renderer::startUI(Window& window, const VulkanContext& context)
{
    ui.init(window, context, *device_, swapchain_, depthFormat_);
}
#endif

void Renderer::recreateSwapchain()
{
    auto [width, height] = window_->framebufferSize();
    while (width == 0 || height == 0) {
        if (window_->shouldClose()) {
            return;
        }
        window_->waitEvents();
        std::tie(width, height) = window_->framebufferSize();
    }
    device_->waitIdle();
    colorView_.reset();
    colorImage_.reset();
    depthView_.reset();
    depthImage_.reset();
    swapchain_.recreate();
#if VR_DEBUG_UI
    ui.rebuild();
#endif
    createAttachments();
    pipeline_->recreate(swapchain_.format(), depthFormat_, device_->msaaSamples());
    static_cast<void>(window_->consumeFramebufferResized());
}

vk::Format Renderer::findDepthFormat() const
{
    constexpr std::array candidates{
        vk::Format::eD32Sfloat,
        vk::Format::eD32SfloatS8Uint,
        vk::Format::eD24UnormS8Uint,
    };
    for (vk::Format format : candidates) {
        const auto properties = device_->physical().getFormatProperties(format);
        if ((properties.optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment) ==
            vk::FormatFeatureFlagBits::eDepthStencilAttachment) {
            return format;
        }
    }
    throw std::runtime_error("No supported depth format found");
}

} // namespace vr
