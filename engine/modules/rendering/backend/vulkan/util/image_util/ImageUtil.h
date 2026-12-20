#pragma once

#include <cstdint>

#include <vulkan/vulkan.h>

// The old transition wrapper is removed; owning upload/render paths author synchronization.
// Access from memory
// Access from transfer
// Access from transfer
// Access from memory
class ImageUtil
{
    public:
    // create an image on the vulkan device
    static void createImage(VkDevice          device,
                            uint32_t          width,
                            uint32_t          height,
                            VkFormat          format,
                            VkImageTiling     tiling,
                            VkImageUsageFlags usage,
                            VkImage&          image);

    // create an imageview on the vulkan device
    static VkImageView createImageView(VkDevice device, VkImage image, VkFormat format, VkImageAspectFlags aspectFlags);
};