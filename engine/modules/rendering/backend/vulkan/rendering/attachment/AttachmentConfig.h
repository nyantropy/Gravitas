#pragma once

#include <vulkan/vulkan.h>

struct AttachmentConfig
{
    uint32_t width  = 1;
    uint32_t height = 1;

    // image
    VkFormat          format          = VK_FORMAT_UNDEFINED;
    VkImageTiling     tiling          = VK_IMAGE_TILING_OPTIMAL;
    VkImageUsageFlags imageUsageFlags = 0;

    // memory
    VkMemoryPropertyFlags memoryPropertyFlags = 0;

    // image view
    VkImageAspectFlags imageAspectFlags = 0;
};
