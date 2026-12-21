#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "VulkanBackendContext.h"
#include "DescriptorSetManager.h"
#include "VulkanShader.h"
#include "VulkanShaderConfig.h"
#include "VulkanResult.h"
#include <array>
#include <optional>
#include <span>

VulkanPipeline::VulkanPipeline(VulkanBackendContext&       backendContext,
                               DescriptorSetManager&       descriptorSetManager,
                               const VulkanPipelineConfig& config)
    : backendContext(backendContext)
{
    // create the vertex shader
    const VulkanShader vertexShader({backendContext.device(), config.vertexShaderPath});
    // create the fragment shader
    std::optional<VulkanShader> fragmentShader;
    if (!config.fragmentShaderPath.empty())
        fragmentShader.emplace(VulkanShaderConfig{backendContext.device(), config.fragmentShaderPath});

    // build a graphics pipeline
    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage  = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertexShader.getShaderModule();
    vertShaderStageInfo.pName  = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = fragmentShader ? fragmentShader->getShaderModule() : VK_NULL_HANDLE;
    fragShaderStageInfo.pName  = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    vertexInputInfo.vertexBindingDescriptionCount   = static_cast<uint32_t>(config.vertexBindings.size());
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(config.vertexAttributes.size());
    vertexInputInfo.pVertexBindingDescriptions      = config.vertexBindings.data();
    vertexInputInfo.pVertexAttributeDescriptions    = config.vertexAttributes.data();

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology               = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount  = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable        = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode             = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth               = 1.0f;
    rasterizer.cullMode                = config.cullMode;
    rasterizer.frontFace               = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable         = config.depthBiasSlope > 0.0f;
    rasterizer.depthBiasSlopeFactor    = config.depthBiasSlope;
    rasterizer.depthBiasConstantFactor = config.depthBiasConstant;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable  = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType                 = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable       = config.depthTestEnable ? VK_TRUE : VK_FALSE;
    depthStencil.depthWriteEnable      = config.depthWriteEnable ? VK_TRUE : VK_FALSE;
    depthStencil.depthCompareOp        = VK_COMPARE_OP_LESS;
    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.stencilTestEnable     = VK_FALSE;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable         = config.blendEnable ? VK_TRUE : VK_FALSE;
    colorBlendAttachment.srcColorBlendFactor = config.srcColorBlendFactor;
    colorBlendAttachment.dstColorBlendFactor = config.dstColorBlendFactor;
    colorBlendAttachment.colorBlendOp        = config.colorBlendOp;
    colorBlendAttachment.srcAlphaBlendFactor = config.srcAlphaBlendFactor;
    colorBlendAttachment.dstAlphaBlendFactor = config.dstAlphaBlendFactor;
    colorBlendAttachment.alphaBlendOp        = config.alphaBlendOp;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType             = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable     = VK_FALSE;
    colorBlending.logicOp           = VK_LOGIC_OP_COPY;
    colorBlending.attachmentCount   = fragmentShader ? 1 : 0;
    colorBlending.pAttachments      = &colorBlendAttachment;
    colorBlending.blendConstants[0] = 0.0f;
    colorBlending.blendConstants[1] = 0.0f;
    colorBlending.blendConstants[2] = 0.0f;
    colorBlending.blendConstants[3] = 0.0f;

    const std::array                 dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates    = dynamicStates.data();

    // Descriptor set layouts: use config override if provided, else backend default layouts.
    const auto&                                  defaultLayouts = descriptorSetManager.getDescriptorSetLayouts();
    const std::span<const VkDescriptorSetLayout> setLayouts =
        config.descriptorSetLayouts.empty() ? std::span<const VkDescriptorSetLayout>(defaultLayouts)
                                            : std::span<const VkDescriptorSetLayout>(config.descriptorSetLayouts);

    // Push constants: omit if size == 0.
    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = config.pushConstantStages;
    pushConstantRange.offset     = 0;
    pushConstantRange.size       = config.pushConstantSize;

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount         = static_cast<uint32_t>(setLayouts.size());
    pipelineLayoutInfo.pSetLayouts            = setLayouts.data();
    pipelineLayoutInfo.pushConstantRangeCount = (config.pushConstantSize > 0) ? 1 : 0;
    pipelineLayoutInfo.pPushConstantRanges    = (config.pushConstantSize > 0) ? &pushConstantRange : nullptr;

    requireVulkanSuccess(vkCreatePipelineLayout(backendContext.device(), &pipelineLayoutInfo, nullptr, &pipelineLayout),
                         "Create pipeline layout");

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount          = fragmentShader ? 2 : 1;
    pipelineInfo.pStages             = shaderStages;
    pipelineInfo.pVertexInputState   = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState      = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState   = &multisampling;
    pipelineInfo.pDepthStencilState  = &depthStencil;
    pipelineInfo.pColorBlendState    = &colorBlending;
    pipelineInfo.pDynamicState       = &dynamicState;
    pipelineInfo.layout              = pipelineLayout;
    pipelineInfo.renderPass          = config.vkRenderPass;
    pipelineInfo.subpass             = 0;
    pipelineInfo.basePipelineHandle  = VK_NULL_HANDLE;

    const VkResult result = vkCreateGraphicsPipelines(
        backendContext.device(), VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline);
    if (result != VK_SUCCESS)
    {
        // A failed native pipeline creation may still return a handle.
        vkDestroyPipeline(backendContext.device(), graphicsPipeline, nullptr);
        vkDestroyPipelineLayout(backendContext.device(), pipelineLayout, nullptr);
        requireVulkanSuccess(result, "Create graphics pipeline");
    }
}

VulkanPipeline::~VulkanPipeline()
{
    vkDestroyPipeline(backendContext.device(), graphicsPipeline, nullptr);
    vkDestroyPipelineLayout(backendContext.device(), pipelineLayout, nullptr);
}
VkPipelineLayout VulkanPipeline::getPipelineLayout() const
{
    return pipelineLayout;
}
VkPipeline VulkanPipeline::getPipeline() const
{
    return graphicsPipeline;
}
