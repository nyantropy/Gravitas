#pragma once

#include <vulkan/vulkan.h>
#include <vector>

struct FramebufferManagerConfig
{
    VkRenderPass             vkRenderpass        = VK_NULL_HANDLE;
    VkImageView              attachmentImageView = VK_NULL_HANDLE;
    std::vector<VkImageView> colorImageViews;
    uint32_t                 width            = 0;
    uint32_t                 height           = 0;
    uint32_t                 framebufferCount = 0;

    // Set to false for render passes with no depth attachment (e.g. UI overlay).
    // When false, attachmentImageView is ignored.
    bool hasDepthAttachment = true;
};
