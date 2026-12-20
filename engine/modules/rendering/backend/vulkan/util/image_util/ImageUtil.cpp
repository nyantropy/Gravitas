#include "ImageUtil.h"

#include "VulkanResult.h"
#include <stdexcept>

// create an image on the vulkan device
void ImageUtil::createImage(VkDevice          device,
                            uint32_t          width,
                            uint32_t          height,
                            VkFormat          format,
                            VkImageTiling     tiling,
                            VkImageUsageFlags usage,
                            VkImage&          image)
{
    VkImageCreateInfo imageInfo{};
    imageInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType     = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width  = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth  = 1;
    imageInfo.mipLevels     = 1;
    imageInfo.arrayLayers   = 1;
    imageInfo.format        = format;
    imageInfo.tiling        = tiling;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage         = usage;
    imageInfo.samples       = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;

    VkImage created = VK_NULL_HANDLE;
    requireVulkanSuccess(vkCreateImage(device, &imageInfo, nullptr, &created), "failed to create image");
    image = created;
}

// create an imageview on the vulkan device
VkImageView ImageUtil::createImageView(VkDevice device, VkImage image, VkFormat format, VkImageAspectFlags aspectFlags)
{
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image                           = image;
    viewInfo.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format                          = format;
    viewInfo.subresourceRange.aspectMask     = aspectFlags;
    viewInfo.subresourceRange.baseMipLevel   = 0;
    viewInfo.subresourceRange.levelCount     = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount     = 1;

    VkImageView imageView = VK_NULL_HANDLE;
    requireVulkanSuccess(vkCreateImageView(device, &viewInfo, nullptr, &imageView), "failed to create image view");

    return imageView;
}
