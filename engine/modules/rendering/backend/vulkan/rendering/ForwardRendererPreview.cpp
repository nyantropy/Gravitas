#include "ForwardRenderer.h"
#include <algorithm>
#include <memory>

#include "Attachment.h"
#include "AttachmentConfig.h"
#include "RenderResourceManager.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"
#include "output/IFrameOutputTarget.h"

void ForwardRenderer::destroyEditorPreviewTarget()
{
    if (previewTarget.texture)
        resourceSystem->unregisterTexture(previewTarget.texture);
    if (previewTarget.sampler != VK_NULL_HANDLE)
        vkDestroySampler(backendContext.device(), previewTarget.sampler, nullptr);
    previewTarget = {};
}

texture_id_type ForwardRenderer::ensureEditorPreviewTarget(uint32_t width, uint32_t height)
{
    width  = std::max(1u, width);
    height = std::max(1u, height);
    if (previewTarget.texture)
    {
        const auto extent = previewTarget.color->extent();
        if (extent.width == width && extent.height == height)
            return previewTarget.texture;
    }

    AttachmentConfig colorConfig;
    colorConfig.width  = width;
    colorConfig.height = height;
    colorConfig.format = frameOutputTarget->getFormat();
    colorConfig.tiling = VK_IMAGE_TILING_OPTIMAL;
    colorConfig.imageUsageFlags =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    colorConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    colorConfig.imageAspectFlags    = VK_IMAGE_ASPECT_COLOR_BIT;
    auto color                      = std::make_unique<Attachment>(backendContext, colorConfig);

    AttachmentConfig depthConfig;
    depthConfig.width  = width;
    depthConfig.height = height;
    depthConfig.format = depthFormat;
    depthConfig.tiling = VK_IMAGE_TILING_OPTIMAL;
    depthConfig.imageUsageFlags =
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    depthConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    depthConfig.imageAspectFlags    = VK_IMAGE_ASPECT_DEPTH_BIT;
    auto depth                      = std::make_unique<Attachment>(backendContext, depthConfig);

    requireVulkanSuccess(vkDeviceWaitIdle(backendContext.device()), "failed to wait before changing preview output");
    clearFrameGraph();
    previewTarget.color.swap(color);
    previewTarget.depth.swap(depth);
    try
    {
        buildFrameGraph();
        if (previewTarget.sampler == VK_NULL_HANDLE)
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

            VkSampler sampler;
            requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &sampler),
                                 "failed to create editor preview sampler");
            previewTarget.sampler = sampler;
        }
        // Retained UI commands already reference this texture when the target changes size.
        previewTarget.texture = resourceSystem->registerSampledImageTexture("editor_preview_color",
                                                                            previewTarget.color->getImageView(),
                                                                            previewTarget.sampler,
                                                                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                                                            static_cast<int>(width),
                                                                            static_cast<int>(height));
    }
    catch (...)
    {
        // Registration is the last step. Earlier failures leave the prior UI texture intact.
        clearFrameGraph();
        previewTarget.color.swap(color);
        previewTarget.depth.swap(depth);
        if (!previewTarget.texture)
            destroyEditorPreviewTarget();
        buildFrameGraph();
        throw;
    }
    return previewTarget.texture;
}

void ForwardRenderer::releaseEditorPreviewTarget()
{
    if (!previewTarget.texture)
        return;

    requireVulkanSuccess(vkDeviceWaitIdle(backendContext.device()), "failed to wait before changing preview output");
    clearFrameGraph();
    destroyEditorPreviewTarget();
    if (frameOutputTarget && depthAttachment && resourceSystem && threadPool)
        buildFrameGraph();
}
