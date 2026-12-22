#include "ShadowMaps.h"

#include "Attachment.h"
#include "AttachmentConfig.h"
#include "FormatUtil.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

ShadowMaps::ShadowMaps(VulkanBackendContext& context) : device(context.device())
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
    depth.front()                = std::make_unique<Attachment>(context, config);
    // Each point has a separate 3 x 2 atlas so a moving light only invalidates its own image.
    constexpr uint32_t faceSize = 256;
    config.width                = 3 * faceSize;
    config.height               = 2 * faceSize;
    for (size_t slot = 1; slot < depth.size(); ++slot)
        depth[slot] = std::make_unique<Attachment>(context, config);

    VkSamplerCreateInfo info{};
    info.sType     = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    info.magFilter = info.minFilter = VK_FILTER_NEAREST;
    info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    info.borderColor                                          = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    info.compareEnable                                        = VK_TRUE;
    info.compareOp                                            = VK_COMPARE_OP_LESS_OR_EQUAL;
    requireVulkanSuccess(vkCreateSampler(device, &info, nullptr, &sampler), "Create shadow sampler");
    for (size_t slot = 0; slot < depth.size(); ++slot)
        sampledDepth[slot] = {sampler, depth[slot]->getImageView(), VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
}

ShadowMaps::~ShadowMaps()
{
    vkDestroySampler(device, sampler, nullptr);
}
