#include "ParticleRenderStage.h"
#include "VulkanBackendContext.h"
#include "DescriptorSetManager.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "FramebufferManager.h"
#include "FramebufferManagerConfig.h"
#include "VulkanResult.h"
#include "VulkanStaticVertexDescription.h"
#include "GraphicsConstants.h"
#include <array>
#include <cstddef>

namespace
{
    void setAdditiveBlending(VulkanPipelineConfig& config)
    {
        config.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        config.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        config.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        config.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    }
} // namespace
ParticleRenderStage::ParticleRenderStage(RenderResourceManager&          resources,
                                         VulkanBackendContext&           backendContext,
                                         DescriptorSetManager&           descriptorSetManager,
                                         const std::vector<VkImageView>& colorImageViews,
                                         uint32_t                        framebufferCount,
                                         VkFormat                        colorFormat,
                                         VkExtent2D                      renderExtent,
                                         VkImageView                     depthImageView,
                                         VkFormat                        depthFormat,
                                         GtsResourceHandle               outputHandle,
                                         GtsResourceHandle               depthHandle,
                                         VkImageLayout                   colorInitialLayout,
                                         VkImageLayout                   colorFinalLayout,
                                         SceneSource                     dataSource)
    : GtsRenderStage(dataSource == SceneSource::EditorPreview ? "EditorPreviewParticleRenderStage"
                                                              : "ParticleRenderStage"),
      resources(resources), backendContext(backendContext), descriptorSetManager(descriptorSetManager),
      renderExtent(renderExtent), outputHandle(outputHandle), depthHandle(depthHandle),
      colorFinalLayout(colorFinalLayout), dataSource(dataSource),
      instanceBuffer(backendContext, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1024u * sizeof(ParticleGpuInstance)),
      meshInstanceBuffer(backendContext, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, 1024u * sizeof(ParticleMeshGpuInstance))
{
    VulkanRenderPassConfig rpConfig;
    rpConfig.colorFormat           = colorFormat;
    rpConfig.depthFormat           = depthFormat;
    rpConfig.colorLoadOp           = VK_ATTACHMENT_LOAD_OP_LOAD;
    rpConfig.colorInitialLayout    = colorInitialLayout;
    rpConfig.colorFinalLayout      = colorFinalLayout;
    rpConfig.depthLoadOp           = VK_ATTACHMENT_LOAD_OP_LOAD;
    rpConfig.depthInitialLayout    = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    rpConfig.depthFinalLayout      = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    rpConfig.depthAttachmentLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    rpConfig.hasDepthAttachment    = true;
    renderPass                     = std::make_unique<VulkanRenderPass>(backendContext, rpConfig);

    VkVertexInputBindingDescription billboardBinding{};
    billboardBinding.binding   = 0;
    billboardBinding.stride    = sizeof(ParticleGpuInstance);
    billboardBinding.inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;

    std::array<VkVertexInputAttributeDescription, 5> billboardAttributes{};
    billboardAttributes[0].binding  = 0;
    billboardAttributes[0].location = 0;
    billboardAttributes[0].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    billboardAttributes[0].offset   = offsetof(ParticleGpuInstance, positionSize);

    billboardAttributes[1].binding  = 0;
    billboardAttributes[1].location = 1;
    billboardAttributes[1].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    billboardAttributes[1].offset   = offsetof(ParticleGpuInstance, color);

    billboardAttributes[2].binding  = 0;
    billboardAttributes[2].location = 2;
    billboardAttributes[2].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    billboardAttributes[2].offset   = offsetof(ParticleGpuInstance, uvRect);

    billboardAttributes[3].binding  = 0;
    billboardAttributes[3].location = 3;
    billboardAttributes[3].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    billboardAttributes[3].offset   = offsetof(ParticleGpuInstance, rotationPad);

    billboardAttributes[4].binding  = 0;
    billboardAttributes[4].location = 4;
    billboardAttributes[4].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    billboardAttributes[4].offset   = offsetof(ParticleGpuInstance, shapeData);

    VulkanPipelineConfig alphaConfig;
    alphaConfig.vertexShaderPath   = GraphicsConstants::PARTICLE_V_SHADER_PATH;
    alphaConfig.fragmentShaderPath = GraphicsConstants::PARTICLE_F_SHADER_PATH;
    alphaConfig.vkRenderPass       = renderPass->getRenderPass();
    alphaConfig.vertexBindings     = {billboardBinding};
    alphaConfig.vertexAttributes =
        std::vector<VkVertexInputAttributeDescription>(billboardAttributes.begin(), billboardAttributes.end());
    alphaConfig.cullMode             = VK_CULL_MODE_NONE;
    alphaConfig.depthTestEnable      = true;
    alphaConfig.depthWriteEnable     = false;
    alphaConfig.blendEnable          = true;
    alphaConfig.srcColorBlendFactor  = VK_BLEND_FACTOR_SRC_ALPHA;
    alphaConfig.dstColorBlendFactor  = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    alphaConfig.srcAlphaBlendFactor  = VK_BLEND_FACTOR_ONE;
    // Keep an opaque background opaque when the finished preview is sampled by the UI.
    alphaConfig.dstAlphaBlendFactor  = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    alphaConfig.pushConstantSize     = 0;
    alphaConfig.descriptorSetLayouts = {
        descriptorSetManager.getDescriptorSetLayouts()[0],
        descriptorSetManager.getDescriptorSetLayouts()[2],
        descriptorSetManager.getDescriptorSetLayouts()[2],
    };
    pipelineAlpha = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, alphaConfig);

    VulkanPipelineConfig additiveConfig = alphaConfig;
    setAdditiveBlending(additiveConfig);
    pipelineAdditive = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, additiveConfig);

    VkVertexInputBindingDescription meshBinding{};
    meshBinding.binding   = 1;
    meshBinding.stride    = sizeof(ParticleMeshGpuInstance);
    meshBinding.inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;

    auto vertexAttrs = VulkanStaticVertexDescription::getAttributeDescriptions();
    std::vector<VkVertexInputAttributeDescription> attrs(vertexAttrs.begin(), vertexAttrs.end());

    for (uint32_t i = 0; i < 4; ++i)
    {
        VkVertexInputAttributeDescription attr{};
        attr.binding  = 1;
        attr.location = 5 + i;
        attr.format   = VK_FORMAT_R32G32B32A32_SFLOAT;
        attr.offset   = offsetof(ParticleMeshGpuInstance, modelMatrix) + sizeof(glm::vec4) * i;
        attrs.push_back(attr);
    }

    VkVertexInputAttributeDescription colorAttr{};
    colorAttr.binding  = 1;
    colorAttr.location = 9;
    colorAttr.format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    colorAttr.offset   = offsetof(ParticleMeshGpuInstance, color);
    attrs.push_back(colorAttr);

    VkVertexInputAttributeDescription uvAttr{};
    uvAttr.binding  = 1;
    uvAttr.location = 10;
    uvAttr.format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    uvAttr.offset   = offsetof(ParticleMeshGpuInstance, uvTransform);
    attrs.push_back(uvAttr);

    VulkanPipelineConfig meshAlphaConfig = alphaConfig;
    meshAlphaConfig.vertexShaderPath     = GraphicsConstants::PARTICLE_MESH_V_SHADER_PATH;
    meshAlphaConfig.fragmentShaderPath   = GraphicsConstants::PARTICLE_MESH_F_SHADER_PATH;
    meshAlphaConfig.vertexBindings       = {VulkanStaticVertexDescription::getBindingDescription(), meshBinding};
    meshAlphaConfig.vertexAttributes     = attrs;
    meshAlphaConfig.descriptorSetLayouts = {
        descriptorSetManager.getDescriptorSetLayouts()[0],
        descriptorSetManager.getDescriptorSetLayouts()[2],
    };
    pipelineMeshAlpha = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, meshAlphaConfig);

    VulkanPipelineConfig meshAdditiveConfig = meshAlphaConfig;
    setAdditiveBlending(meshAdditiveConfig);
    pipelineMeshAdditive = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, meshAdditiveConfig);

    FramebufferManagerConfig fbConfig;
    fbConfig.vkRenderpass        = renderPass->getRenderPass();
    fbConfig.colorImageViews     = colorImageViews;
    fbConfig.attachmentImageView = depthImageView;
    fbConfig.width               = renderExtent.width;
    fbConfig.height              = renderExtent.height;
    fbConfig.framebufferCount    = framebufferCount;
    fbConfig.hasDepthAttachment  = true;
    framebuffers                 = std::make_unique<FramebufferManager>(backendContext, fbConfig);

    try
    {
        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter               = VK_FILTER_NEAREST;
        samplerInfo.minFilter               = VK_FILTER_NEAREST;
        samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.anisotropyEnable        = VK_FALSE;
        samplerInfo.maxAnisotropy           = 1.0f;
        samplerInfo.borderColor             = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
        samplerInfo.unnormalizedCoordinates = VK_FALSE;
        samplerInfo.compareEnable           = VK_FALSE;
        samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
        samplerInfo.mipmapMode              = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.minLod                  = 0.0f;
        samplerInfo.maxLod                  = 0.0f;

        requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &depthSampler),
                             "Create particle depth sampler");

        depthDescriptorSets = descriptorSetManager.allocateForSampledImage(
            depthImageView, depthSampler, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
    }
    catch (...)
    {
        releaseDepthResources();
        throw;
    }
}

ParticleRenderStage::~ParticleRenderStage()
{
    releaseDepthResources();
}
void ParticleRenderStage::releaseDepthResources()
{
    if (!depthDescriptorSets.empty())
    {
        descriptorSetManager.freeSampledImageSets(depthDescriptorSets);
        depthDescriptorSets.clear();
    }

    if (depthSampler != VK_NULL_HANDLE)
    {
        vkDestroySampler(backendContext.device(), depthSampler, nullptr);
        depthSampler = VK_NULL_HANDLE;
    }
}
void ParticleRenderStage::declareResources(GtsFrameGraph& graph)
{
    graph.declareWrite(*this,
                       outputHandle,
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                       VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                       colorFinalLayout);

    // Depth tests and sampling are read-only, but the final DONT_CARE store still counts as a late write.
    graph.declareWrite(*this,
                       depthHandle,
                       VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
                           VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                       VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
                           VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                       VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
}
uint32_t ParticleRenderStage::getLastParticleCount() const
{
    return lastParticleCount;
}
uint32_t ParticleRenderStage::getLastDrawCalls() const
{
    return lastDrawCalls;
}
