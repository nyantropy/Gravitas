#include "ForwardRenderer.h"
#include "output/IFrameOutputTarget.h"
#include "VulkanResult.h"
#include "DescriptorSetManager.h"
#include "VulkanContext.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#include "RendererConfig.h"
#include "VulkanBackendContext.h"
#include "Attachment.h"
#include "AttachmentConfig.h"
#include "RenderResourceManager.h"
#include "RenderCommandExtractor.h"
#include "GraphicsConstants.h"
#include "FormatUtil.h"
#include "FrameManager.h"
#include "ScreenshotManager.h"
#include "VulkanTimestampManager.h"
#include "threading/ThreadPool.h"
#include "GtsPlatformEventBus.h"
#include "GtsFrameEndedEvent.h"
#include "GtsEventTypes.h"
#include <UiCommand.h>
#include "GtsFrameStats.h"
#include "GtsFrameGraph.h"
#include "ForwardFrameGraphBuilder.h"
#include "ObjectUBO.h"
#include "output/HeadlessFrameOutputTarget.h"
#include "output/WindowedFrameOutputTarget.h"

void ForwardRenderer::destroyEditorPreviewTarget()
{
    if (resourceSystem && editorPreviewTextureID != 0)
        resourceSystem->unregisterTexture(editorPreviewTextureID);
    editorPreviewTextureID = 0;

    if (editorPreviewSampler != VK_NULL_HANDLE)
    {
        vkDestroySampler(backendContext.device(), editorPreviewSampler, nullptr);
        editorPreviewSampler = VK_NULL_HANDLE;
    }

    editorPreviewDepthAttachment.reset();
    editorPreviewColorAttachment.reset();
    editorPreviewExtent = {0, 0};
}

texture_id_type ForwardRenderer::ensureEditorPreviewTarget(uint32_t width, uint32_t height)
{
    width  = std::max(1u, width);
    height = std::max(1u, height);
    if (editorPreviewTextureID != 0 && editorPreviewExtent.width == width && editorPreviewExtent.height == height)
    {
        return editorPreviewTextureID;
    }

    requireVulkanSuccess(vkDeviceWaitIdle(backendContext.device()), "failed to wait before changing preview output");
    clearFrameGraph();
    try
    {
        editorPreviewExtent = {width, height};

        AttachmentConfig colorConfig;
        colorConfig.width               = editorPreviewExtent.width;
        colorConfig.height              = editorPreviewExtent.height;
        colorConfig.format              = frameOutputTarget->getFormat();
        colorConfig.tiling              = VK_IMAGE_TILING_OPTIMAL;
        colorConfig.imageUsageFlags =
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        colorConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        colorConfig.imageAspectFlags    = VK_IMAGE_ASPECT_COLOR_BIT;
        editorPreviewColorAttachment    = std::make_unique<Attachment>(backendContext, colorConfig);

        AttachmentConfig depthConfig;
        depthConfig.width               = editorPreviewExtent.width;
        depthConfig.height              = editorPreviewExtent.height;
        depthConfig.format              = depthFormat;
        depthConfig.tiling              = VK_IMAGE_TILING_OPTIMAL;
        depthConfig.imageUsageFlags =
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        depthConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        depthConfig.imageAspectFlags    = VK_IMAGE_ASPECT_DEPTH_BIT;
        editorPreviewDepthAttachment    = std::make_unique<Attachment>(backendContext, depthConfig);

        if (editorPreviewSampler == VK_NULL_HANDLE)
        {
            VkSamplerCreateInfo samplerInfo{};
            samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
            samplerInfo.magFilter               = VK_FILTER_LINEAR;
            samplerInfo.minFilter               = VK_FILTER_LINEAR;
            samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            samplerInfo.anisotropyEnable        = VK_FALSE;
            samplerInfo.maxAnisotropy           = 1.0f;
            samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
            samplerInfo.unnormalizedCoordinates = VK_FALSE;
            samplerInfo.compareEnable           = VK_FALSE;
            samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
            samplerInfo.mipmapMode              = VK_SAMPLER_MIPMAP_MODE_LINEAR;
            samplerInfo.minLod                  = 0.0f;
            samplerInfo.maxLod                  = 0.0f;

            requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &editorPreviewSampler),
                                 "failed to create editor preview sampler");
        }
        // Retained UI commands already reference this texture when the target changes size.
        editorPreviewTextureID =
            resourceSystem->registerSampledImageTexture("editor_preview_color",
                                                        editorPreviewColorAttachment->getImageView(),
                                                        editorPreviewSampler,
                                                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                                        static_cast<int>(editorPreviewExtent.width),
                                                        static_cast<int>(editorPreviewExtent.height));
    }
    catch (...)
    {
        destroyEditorPreviewTarget();
        throw;
    }
    buildFrameGraph();
    return editorPreviewTextureID;
}

void ForwardRenderer::releaseEditorPreviewTarget()
{
    if (editorPreviewTextureID == 0 && editorPreviewColorAttachment == nullptr &&
        editorPreviewDepthAttachment == nullptr && editorPreviewSampler == VK_NULL_HANDLE)
    {
        return;
    }

    requireVulkanSuccess(vkDeviceWaitIdle(backendContext.device()), "failed to wait before changing preview output");
    clearFrameGraph();
    destroyEditorPreviewTarget();
    if (frameOutputTarget && depthAttachment && resourceSystem && threadPool)
        buildFrameGraph();
}
