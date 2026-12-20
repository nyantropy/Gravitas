#include "HeadlessFrameOutputTarget.h"
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include "Attachment.hpp"
#include "AttachmentConfig.h"
#include "GraphicsConstants.h"
#include "IFrameOutputTarget.h"
#include "VulkanBackendContext.h"

HeadlessFrameOutputTarget::HeadlessFrameOutputTarget(VulkanBackendContext& backendContext,
                                                     uint32_t              width,
                                                     uint32_t              height,
                                                     VkFormat              colorFormat)
    : extent{width, height}, format(colorFormat)
{
    colorAttachments.reserve(GraphicsConstants::MAX_FRAMES_IN_FLIGHT);
    images.reserve(GraphicsConstants::MAX_FRAMES_IN_FLIGHT);
    imageViews.reserve(GraphicsConstants::MAX_FRAMES_IN_FLIGHT);

    for (uint32_t i = 0; i < GraphicsConstants::MAX_FRAMES_IN_FLIGHT; ++i)
    {
        AttachmentConfig colorConfig;
        colorConfig.width               = width;
        colorConfig.height              = height;
        colorConfig.format              = colorFormat;
        colorConfig.tiling              = VK_IMAGE_TILING_OPTIMAL;
        colorConfig.imageUsageFlags     = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        colorConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        colorConfig.imageAspectFlags    = VK_IMAGE_ASPECT_COLOR_BIT;

        colorAttachments.push_back(std::make_unique<Attachment>(backendContext, colorConfig));
        images.push_back(colorAttachments.back()->getImage());
        imageViews.push_back(colorAttachments.back()->getImageView());
    }
}

FrameOutputBeginResult HeadlessFrameOutputTarget::beginFrame(uint32_t currentFrame, VkSemaphore imageAvailableSemaphore)
{
    (void)imageAvailableSemaphore;
    return {.imageIndex = currentFrame, .waitSemaphore = VK_NULL_HANDLE};
}

bool HeadlessFrameOutputTarget::endFrame(uint32_t imageIndex, VkSemaphore renderFinishedSemaphore)
{
    (void)imageIndex;
    (void)renderFinishedSemaphore;
    return false;
}

const std::vector<VkImage>& HeadlessFrameOutputTarget::getImages() const
{
    return images;
}

const std::vector<VkImageView>& HeadlessFrameOutputTarget::getImageViews() const
{
    return imageViews;
}

VkFormat HeadlessFrameOutputTarget::getFormat() const
{
    return format;
}

VkExtent2D HeadlessFrameOutputTarget::getExtent() const
{
    return extent;
}

VkPresentModeKHR HeadlessFrameOutputTarget::getPresentMode() const
{
    return VK_PRESENT_MODE_IMMEDIATE_KHR;
}

bool HeadlessFrameOutputTarget::requiresRenderFinishedSemaphore() const
{
    return false;
}

VkImageLayout HeadlessFrameOutputTarget::getUiInitialLayout() const
{
    return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
}

VkImageLayout HeadlessFrameOutputTarget::getUiFinalLayout() const
{
    return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
}

HeadlessFrameOutputTarget::~HeadlessFrameOutputTarget() = default;
