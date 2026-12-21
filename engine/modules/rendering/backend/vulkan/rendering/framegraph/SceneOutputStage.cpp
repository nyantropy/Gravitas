#include "SceneOutputStage.h"
#include "Attachment.h"
#include "RenderCommand.h"
#include "VulkanResult.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <vector>
#include <vulkan/vulkan.h>
#include "FramebufferManager.h"
#include "FramebufferManagerConfig.h"
#include "GraphicsConstants.h"
#include "GtsFrameGraph.h"
#include "GtsRenderStage.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "RenderViewport.h"
#include "DescriptorSetManager.h"
#include "VulkanBackendContext.h"

SceneOutputStage::SceneOutputStage(VulkanBackendContext&      backendContext,
                                   DescriptorSetManager&      descriptorSetManager,
                                   const Image                scene,
                                   const Target               target,
                                   const std::optional<Image> bloom)
    : GtsRenderStage(target.bloomTarget ? "BloomPrefilterStage" : "SceneOutputStage"), backendContext(backendContext),
      descriptorSetManager(descriptorSetManager), sourceExtent(scene.attachment.extent()), sourceHandle(scene.handle),
      outputHandle(target.handle), outputFinalLayout(target.finalLayout),
      outputExtent(target.bloomTarget ? target.bloomTarget->extent() : backendContext.frameOutputExtent()),
      bloomHandle(bloom ? bloom->handle : GTS_INVALID_RESOURCE), bloomPrefilter(target.bloomTarget != nullptr)
{
    VulkanRenderPassConfig rpConfig;
    rpConfig.colorFormat        = target.format;
    rpConfig.colorLoadOp        = VK_ATTACHMENT_LOAD_OP_CLEAR;
    rpConfig.colorInitialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    rpConfig.colorFinalLayout   = outputFinalLayout;
    rpConfig.hasDepthAttachment = false;
    renderPass                  = std::make_unique<VulkanRenderPass>(backendContext, rpConfig);

    VulkanPipelineConfig pConfig;
    pConfig.vertexShaderPath = GraphicsConstants::UPSCALE_V_SHADER_PATH;
    pConfig.fragmentShaderPath =
        bloomPrefilter ? GraphicsConstants::BLOOM_F_SHADER_PATH : GraphicsConstants::UPSCALE_F_SHADER_PATH;
    pConfig.vkRenderPass         = renderPass->getRenderPass();
    pConfig.vertexBindings       = {};
    pConfig.vertexAttributes     = {};
    pConfig.depthTestEnable      = false;
    pConfig.depthWriteEnable     = false;
    pConfig.cullMode             = VK_CULL_MODE_NONE;
    pConfig.blendEnable          = false;
    pConfig.pushConstantSize     = sizeof(SceneOutputPushConstants);
    pConfig.pushConstantStages   = VK_SHADER_STAGE_FRAGMENT_BIT;
    pConfig.descriptorSetLayouts = {descriptorSetManager.getDescriptorSetLayouts()[2]};
    pipeline                     = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfig);

    FramebufferManagerConfig fbConfig;
    fbConfig.vkRenderpass       = renderPass->getRenderPass();
    fbConfig.hasDepthAttachment = false;
    if (target.bloomTarget)
    {
        fbConfig.colorImageViews  = {target.bloomTarget->getImageView()};
        fbConfig.width            = outputExtent.width;
        fbConfig.height           = outputExtent.height;
        fbConfig.framebufferCount = 1;
    }
    framebuffers = std::make_unique<FramebufferManager>(backendContext, fbConfig);

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    const auto filter                   = bloomPrefilter || bloom ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    samplerInfo.magFilter               = filter;
    samplerInfo.minFilter               = filter;
    samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable        = VK_FALSE;
    samplerInfo.maxAnisotropy           = 1.0f;
    samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable           = VK_FALSE;
    samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode              = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.minLod                  = 0.0f;
    samplerInfo.maxLod                  = 0.0f;

    requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &sourceSampler),
                         "failed to create scene output sampler");

    try
    {
        // The output shader declares both bindings even when the bloom branch is disabled.
        const auto       sceneView = scene.attachment.getImageView();
        const std::array images{
            VkDescriptorImageInfo{sourceSampler, sceneView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            VkDescriptorImageInfo{sourceSampler,
                                  bloom ? bloom->attachment.getImageView() : sceneView,
                                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        sourceDescriptorSets = descriptorSetManager.allocateForSampledImages(images);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

SceneOutputStage::~SceneOutputStage()
{
    releaseResources();
}

void SceneOutputStage::declareResources(GtsFrameGraph& graph)
{
    for (const auto input : {sourceHandle, bloomHandle})
    {
        if (input != GTS_INVALID_RESOURCE)
            graph.declareRead(*this,
                              input,
                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                              VK_ACCESS_SHADER_READ_BIT,
                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    graph.declareWrite(*this,
                       outputHandle,
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                       VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                       outputFinalLayout);
}

void SceneOutputStage::record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame)
{
    std::array<VkClearValue, 1> clearValues{};
    clearValues[0].color = {{0.0f, 0.0f, 0.0f, 1.0f}};

    VkRenderPassBeginInfo rpInfo{};
    rpInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpInfo.renderPass        = renderPass->getRenderPass();
    rpInfo.framebuffer       = framebuffers->getFramebuffers()[bloomPrefilter ? 0 : imageIndex];
    rpInfo.renderArea.offset = {0, 0};
    rpInfo.renderArea.extent = outputExtent;
    rpInfo.clearValueCount   = static_cast<uint32_t>(clearValues.size());
    rpInfo.pClearValues      = clearValues.data();
    vkCmdBeginRenderPass(cmd, &rpInfo, VK_SUBPASS_CONTENTS_INLINE);

    const RenderViewportFrame& viewportFrame = graph.getData<RenderViewportFrame>();
    VkRect2D                   targetRect{};
    if (bloomPrefilter)
        targetRect = {{0, 0}, outputExtent};
    else if (viewportFrame.constrained)
    {
        const auto rect = viewportFrame.outputViewport.clampedTo(static_cast<int>(outputExtent.width),
                                                                 static_cast<int>(outputExtent.height));
        targetRect      = {{rect.x, rect.y}, {static_cast<uint32_t>(rect.width), static_cast<uint32_t>(rect.height)}};
    }
    else
    {
        const uint32_t outputWidth  = std::max(1u, outputExtent.width);
        const uint32_t outputHeight = std::max(1u, outputExtent.height);
        const float    sourceAspect = static_cast<float>(std::max(1u, sourceExtent.width)) /
                                      static_cast<float>(std::max(1u, sourceExtent.height));
        const float    outputAspect = static_cast<float>(outputWidth) / static_cast<float>(outputHeight);

        uint32_t targetWidth  = outputWidth;
        uint32_t targetHeight = outputHeight;
        if (outputAspect > sourceAspect)
        {
            targetWidth =
                std::max(1u, static_cast<uint32_t>(std::round(static_cast<float>(outputHeight) * sourceAspect)));
        }
        else if (outputAspect < sourceAspect)
        {
            targetHeight =
                std::max(1u, static_cast<uint32_t>(std::round(static_cast<float>(outputWidth) / sourceAspect)));
        }

        targetRect = VkRect2D{{static_cast<int32_t>((outputWidth - targetWidth) / 2u),
                               static_cast<int32_t>((outputHeight - targetHeight) / 2u)},
                              {targetWidth, targetHeight}};
    }

    VkViewport viewport{};
    viewport.x        = static_cast<float>(targetRect.offset.x);
    viewport.y        = static_cast<float>(targetRect.offset.y);
    viewport.width    = static_cast<float>(targetRect.extent.width);
    viewport.height   = static_cast<float>(targetRect.extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    vkCmdSetScissor(cmd, 0, 1, &targetRect);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
    vkCmdBindDescriptorSets(cmd,
                            VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline->getPipelineLayout(),
                            0,
                            1,
                            &sourceDescriptorSets[currentFrame],
                            0,
                            nullptr);

    const uint32_t           sourceWidth  = std::max(1u, sourceExtent.width);
    const uint32_t           sourceHeight = std::max(1u, sourceExtent.height);
    const RenderViewportRect sourceRect =
        viewportFrame.sceneRenderViewport.clampedTo(static_cast<int>(sourceWidth), static_cast<int>(sourceHeight));
    SceneOutputPushConstants pushConstants{static_cast<float>(sourceRect.x) / static_cast<float>(sourceWidth),
                                           static_cast<float>(sourceRect.y) / static_cast<float>(sourceHeight),
                                           static_cast<float>(sourceRect.width) / static_cast<float>(sourceWidth),
                                           static_cast<float>(sourceRect.height) / static_cast<float>(sourceHeight)};

    if (bloomPrefilter || bloomHandle != GTS_INVALID_RESOURCE)
    {
        const auto& views = graph.getData<std::vector<CameraUploadCommand>>();
        if (!views.empty())
        {
            const auto& lighting        = views.front().lighting;
            pushConstants.exposure      = std::exp2(lighting.exposureEV);
            pushConstants.bloomStrength = lighting.bloomStrength;
        }
    }

    vkCmdPushConstants(cmd,
                       pipeline->getPipelineLayout(),
                       VK_SHADER_STAGE_FRAGMENT_BIT,
                       0,
                       sizeof(SceneOutputPushConstants),
                       &pushConstants);
    if (!bloomPrefilter || pushConstants.bloomStrength > 0.0f)
        vkCmdDraw(cmd, 3, 1, 0, 0);

    vkCmdEndRenderPass(cmd);
}

void SceneOutputStage::releaseResources()
{
    descriptorSetManager.freeSampledImageSets(sourceDescriptorSets);
    sourceDescriptorSets.clear();
    vkDestroySampler(backendContext.device(), sourceSampler, nullptr);
    sourceSampler = VK_NULL_HANDLE;
}
