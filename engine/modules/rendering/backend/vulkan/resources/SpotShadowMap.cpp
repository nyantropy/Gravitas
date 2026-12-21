#include "SpotShadowMap.h"

#include "Attachment.h"
#include "AttachmentConfig.h"
#include "FormatUtil.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

SpotShadowMap::SpotShadowMap(VulkanBackendContext& context) : device(context.device())
{
    format = FormatUtil::findSupportedFormat(context.physicalDevice(),
                                             {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM},
                                             VK_IMAGE_TILING_OPTIMAL,
                                             VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT |
                                                 VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT);

    AttachmentConfig config;
    config.width = config.height = 1024;
    config.format                = format;
    config.imageUsageFlags       = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    config.memoryPropertyFlags   = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    config.imageAspectFlags      = VK_IMAGE_ASPECT_DEPTH_BIT;
    depth                        = std::make_unique<Attachment>(context, config);

    sampledDepth.imageView   = depth->getImageView();
    sampledDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    VkSamplerCreateInfo sampler{};
    sampler.sType     = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sampler.magFilter = sampler.minFilter = VK_FILTER_NEAREST;
    sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sampler.borderColor                                                = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    sampler.compareEnable                                              = VK_TRUE;
    sampler.compareOp                                                  = VK_COMPARE_OP_LESS_OR_EQUAL;
    requireVulkanSuccess(vkCreateSampler(device, &sampler, nullptr, &sampledDepth.sampler), "Create shadow sampler");
}

SpotShadowMap::~SpotShadowMap()
{
    vkDestroySampler(device, sampledDepth.sampler, nullptr);
}
