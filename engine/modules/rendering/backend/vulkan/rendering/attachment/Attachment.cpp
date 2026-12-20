#include "Attachment.h"

#include "AttachmentConfig.h"
#include "ImageUtil.h"
#include "MemoryUtil.h"
#include "VulkanBackendContext.h"

Attachment::Attachment(VulkanBackendContext& backendContext, const AttachmentConfig& config)
    : backendContext(backendContext), imageExtent{config.width, config.height}
{
    try
    {
        // first of all we create an image
        ImageUtil::createImage(backendContext.device(),
                               config.width,
                               config.height,
                               config.format,
                               config.tiling,
                               config.imageUsageFlags,
                               image);

        // then we allocate memory on the device
        MemoryUtil::allocateImageMemory(
            backendContext.device(), backendContext.physicalDevice(), image, config.memoryPropertyFlags, memory);

        // and finally, we create a fitting ImageView
        view = ImageUtil::createImageView(backendContext.device(), image, config.format, config.imageAspectFlags);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

Attachment::~Attachment()
{
    releaseResources();
}

void Attachment::releaseResources()
{
    vkDestroyImageView(backendContext.device(), view, nullptr);
    vkDestroyImage(backendContext.device(), image, nullptr);
    vkFreeMemory(backendContext.device(), memory, nullptr);
}

VkImage Attachment::getImage() const
{
    return image;
}

VkImageView Attachment::getImageView() const
{
    return view;
}

VkExtent2D Attachment::extent() const
{
    return imageExtent;
}
