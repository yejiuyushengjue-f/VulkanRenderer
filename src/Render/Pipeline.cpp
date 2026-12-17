#include "Render/Pipeline.hpp"

#include "Core/VulkanDevice.hpp"
#include "Core/RuntimePaths.hpp"
#include "RendererConfig.hpp"
#include "Resource/Vertex.hpp"

#include <glm/mat4x4.hpp>

#include <algorithm>
#include <array>
#include <fstream>

namespace vr {

Pipeline::Pipeline(
    VulkanDevice& device,
    const std::filesystem::path& vertexShader,
    const std::filesystem::path& fragmentShader,
    vk::Format colorFormat,
    vk::Format depthFormat,
    vk::SampleCountFlagBits samples,
    bool instanceInput)
    : device_(&device), vertexShader_(vertexShader), fragmentShader_(fragmentShader), instanceInput_(instanceInput)
{
    static_assert(sizeof(glm::mat4) == 64, "Model push constant ABI requires a 64-byte mat4");
    createDescriptorLayouts();
    shadow_ = createPipeline(Kind::Shadow, vk::Format::eUndefined, shadowFormat, vk::SampleCountFlagBits::e1);
    recreate(colorFormat, depthFormat, samples);
}

void Pipeline::createDescriptorLayouts()
{
    const vk::DescriptorSetLayoutBinding frameBinding{
        .binding = 0,
        .descriptorType = vk::DescriptorType::eUniformBuffer,
        .descriptorCount = 1,
        .stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
    };
    const vk::DescriptorSetLayoutBinding shadowBinding{
        .binding = 1,
        .descriptorType = vk::DescriptorType::eCombinedImageSampler,
        .descriptorCount = 1,
        .stageFlags = vk::ShaderStageFlagBits::eFragment,
    };
    const std::array bindings{frameBinding, shadowBinding};
    frameDescriptorSetLayout_ = vk::raii::DescriptorSetLayout(device_->logical(), {
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    });
    std::array<vk::DescriptorSetLayoutBinding, 6> materialBindings{};
    for (uint32_t i = 0; i < materialBindings.size(); ++i) {
        materialBindings[i] = vk::DescriptorSetLayoutBinding{
            .binding=i, .descriptorType=i == 5 ? vk::DescriptorType::eUniformBuffer : vk::DescriptorType::eCombinedImageSampler,
            .descriptorCount=1, .stageFlags=vk::ShaderStageFlagBits::eFragment};
    }
    materialDescriptorSetLayout_ = vk::raii::DescriptorSetLayout(device_->logical(), {
        .bindingCount = uint32_t(materialBindings.size()), .pBindings = materialBindings.data()});
    const std::array rawLayouts{*frameDescriptorSetLayout_, *materialDescriptorSetLayout_};
    const vk::PushConstantRange pushRange{
        .stageFlags = vk::ShaderStageFlagBits::eVertex,
        .offset = 0,
        .size = static_cast<uint32_t>(sizeof(glm::mat4)),
    };
    layout_ = vk::raii::PipelineLayout(device_->logical(), {
        .setLayoutCount = static_cast<uint32_t>(rawLayouts.size()),
        .pSetLayouts = rawLayouts.data(),
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pushRange,
    });
}

void Pipeline::recreate(vk::Format colorFormat, vk::Format depthFormat, vk::SampleCountFlagBits samples)
{
    pipeline_ = createPipeline(Kind::Main, colorFormat, depthFormat, samples);
    if (!instanceInput_) blend_ = createPipeline(Kind::Blend, colorFormat, depthFormat, samples);
    debug_ = createPipeline(Kind::Debug, colorFormat, depthFormat, samples);
}

vk::raii::Pipeline Pipeline::createPipeline(Kind kind, vk::Format colorFormat, vk::Format depthFormat, vk::SampleCountFlagBits samples)
{
    const bool shadow = kind == Kind::Shadow;
    const bool debug = kind == Kind::Debug;
    const auto vertexCode = readSpirv(shadow ? runtimeFile(config::shadowShaderPath)
        : debug ? runtimeFile(config::debugVertexPath) : vertexShader_);
    const vk::raii::ShaderModule vertexModule(device_->logical(), {
        .codeSize = vertexCode.size() * sizeof(uint32_t), .pCode = vertexCode.data()});
    vk::raii::ShaderModule fragmentModule = nullptr;
    {
        const auto code = readSpirv(shadow ? runtimeFile(config::shadowFragmentPath) : debug ? runtimeFile(config::debugFragmentPath) : fragmentShader_);
        fragmentModule = vk::raii::ShaderModule(device_->logical(), {
            .codeSize = code.size() * sizeof(uint32_t), .pCode = code.data()});
    }
    const std::array stages{
        vk::PipelineShaderStageCreateInfo{
            .stage = vk::ShaderStageFlagBits::eVertex, .module = *vertexModule, .pName = "main"},
        vk::PipelineShaderStageCreateInfo{
            .stage = vk::ShaderStageFlagBits::eFragment, .module = *fragmentModule, .pName = "main"},
    };
    const bool instances = kind == Kind::Main && instanceInput_;
    static_assert(sizeof(glm::vec4) == 16 && sizeof(glm::mat4) == 4 * sizeof(glm::vec4));
    constexpr std::array bindings{
        Vertex::bindingDescription(),
        vk::VertexInputBindingDescription{
            .binding = 1, .stride = sizeof(glm::mat4), .inputRate = vk::VertexInputRate::eInstance}};
    constexpr auto meshAttributes = Vertex::attributeDescriptions();
    std::array<vk::VertexInputAttributeDescription, meshAttributes.size() + 4> attributes{};
    std::copy(meshAttributes.begin(), meshAttributes.end(), attributes.begin());
    if (shadow) attributes[3] = meshAttributes[5]; // Position, RGBA, UV0, UV1.
    if (instances) {
        for (uint32_t column = 0; column < 4; ++column) {
            attributes[4 + column] = vk::VertexInputAttributeDescription{
                .location = 4 + column, .binding = 1, .format = vk::Format::eR32G32B32A32Sfloat,
                .offset = column * static_cast<uint32_t>(sizeof(glm::vec4))};
        }
    }
    const vk::PipelineVertexInputStateCreateInfo vertexInput{
        .vertexBindingDescriptionCount = debug ? 0U : instances ? 2U : 1U,
        .pVertexBindingDescriptions = bindings.data(),
        .vertexAttributeDescriptionCount = debug ? 0U : shadow ? 4U :
            static_cast<uint32_t>(instances ? 8 : meshAttributes.size()),
        .pVertexAttributeDescriptions = attributes.data(),
    };
    const vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList};
    const vk::PipelineViewportStateCreateInfo viewportState{.viewportCount = 1, .scissorCount = 1};
    const vk::PipelineRasterizationStateCreateInfo rasterization{
        .depthClampEnable = vk::False,
        .rasterizerDiscardEnable = vk::False,
        .polygonMode = vk::PolygonMode::eFill,
        .cullMode = kind == Kind::Main ? vk::CullModeFlagBits::eBack : vk::CullModeFlagBits::eNone,
        .frontFace = vk::FrontFace::eCounterClockwise,
        .depthBiasEnable = shadow,
        .depthBiasConstantFactor = 2.0F,
        .depthBiasSlopeFactor = 1.75F,
        .lineWidth = 1.0F,
    };
    const vk::PipelineMultisampleStateCreateInfo multisampling{
        .rasterizationSamples = samples,
        .sampleShadingEnable = !shadow && !debug,
        .minSampleShading = config::minSampleShading,
    };
    const vk::PipelineDepthStencilStateCreateInfo depthStencil{
        .depthTestEnable = !debug,
        .depthWriteEnable = !debug && kind != Kind::Blend,
        .depthCompareOp = vk::CompareOp::eLess,
        .depthBoundsTestEnable = vk::False,
        .stencilTestEnable = vk::False,
    };
    const vk::PipelineColorBlendAttachmentState blendAttachment{
        .blendEnable = kind == Kind::Blend,
        .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
        .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
        .colorBlendOp = vk::BlendOp::eAdd,
        .srcAlphaBlendFactor = vk::BlendFactor::eOne,
        .dstAlphaBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
        .alphaBlendOp = vk::BlendOp::eAdd,
        .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                          vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA,
    };
    const vk::PipelineColorBlendStateCreateInfo colorBlend{
        .logicOpEnable = vk::False,
        .attachmentCount = shadow ? 0U : 1U,
        .pAttachments = &blendAttachment,
    };
    constexpr std::array dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor,
        vk::DynamicState::eCullMode, vk::DynamicState::eFrontFace};
    const vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = debug || instances ? 2u : static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data(),
    };
    vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> chain{
        {
            .stageCount = static_cast<uint32_t>(stages.size()),
            .pStages = stages.data(),
            .pVertexInputState = &vertexInput,
            .pInputAssemblyState = &inputAssembly,
            .pViewportState = &viewportState,
            .pRasterizationState = &rasterization,
            .pMultisampleState = &multisampling,
            .pDepthStencilState = &depthStencil,
            .pColorBlendState = &colorBlend,
            .pDynamicState = &dynamicState,
            .layout = *layout_,
        },
        {
            .colorAttachmentCount = shadow ? 0U : 1U,
            .pColorAttachmentFormats = &colorFormat,
            .depthAttachmentFormat = depthFormat,
        },
    };
    return vk::raii::Pipeline(device_->logical(), nullptr, chain.get<vk::GraphicsPipelineCreateInfo>());
}

std::vector<uint32_t> Pipeline::readSpirv(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file) {
        throw std::runtime_error("Failed to open SPIR-V shader: " + path.string());
    }
    const std::streamsize byteCount = file.tellg();
    require(byteCount > 0 && byteCount % 4 == 0, "SPIR-V file has an invalid size");
    std::vector<uint32_t> code(static_cast<size_t>(byteCount) / sizeof(uint32_t));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(code.data()), byteCount);
    require(static_cast<bool>(file), "Failed to read SPIR-V shader");
    return code;
}

} // namespace vr
