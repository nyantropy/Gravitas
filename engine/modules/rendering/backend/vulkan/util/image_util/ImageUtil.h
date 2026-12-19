#pragma once

#include <cstdint>

#include <vulkan/vulkan.h>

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

    static void transitionImageLayout(VkDevice      device,
                                      VkCommandPool commandPool,
                                      VkQueue       graphicsQueue,
                                      VkImage       image,
                                      VkFormat      format,
                                      VkImageLayout oldLayout,
                                      VkImageLayout newLayout);
};