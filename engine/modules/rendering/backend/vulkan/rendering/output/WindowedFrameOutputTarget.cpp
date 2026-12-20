#include "WindowedFrameOutputTarget.h"

#include <stdexcept>
#include "IFrameOutputTarget.h"
#include "VulkanBackendContext.h"

FrameOutputBeginResult WindowedFrameOutputTarget::beginFrame(uint32_t currentFrame, VkSemaphore imageAvailableSemaphore)
{
    (void)currentFrame;

    uint32_t imageIndex = 0;
    VkResult result     = vkAcquireNextImageKHR(backendContext.device(),
                                                backendContext.swapChain(),
                                                UINT64_MAX,
                                                imageAvailableSemaphore,
                                                VK_NULL_HANDLE,
                                                &imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR)
        return {.imageIndex = UINT32_MAX, .waitSemaphore = VK_NULL_HANDLE};

    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        throw std::runtime_error("failed to acquire swap chain image!");

    return {.imageIndex = imageIndex, .waitSemaphore = imageAvailableSemaphore};
}

bool WindowedFrameOutputTarget::endFrame(uint32_t imageIndex, VkSemaphore renderFinishedSemaphore)
{
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores    = &renderFinishedSemaphore;

    VkSwapchainKHR swapChains[] = {backendContext.swapChain()};
    presentInfo.swapchainCount  = 1;
    presentInfo.pSwapchains     = swapChains;
    presentInfo.pImageIndices   = &imageIndex;

    VkResult result = vkQueuePresentKHR(backendContext.presentQueue(), &presentInfo);
    if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR)
        return true;
    if (result != VK_SUCCESS)
        throw std::runtime_error("failed to present swap chain image!");
    return false;
}

const std::vector<VkImage>& WindowedFrameOutputTarget::getImages() const
{
    return backendContext.swapChainImages();
}

const std::vector<VkImageView>& WindowedFrameOutputTarget::getImageViews() const
{
    return backendContext.swapChainImageViews();
}

VkFormat WindowedFrameOutputTarget::getFormat() const
{
    return backendContext.swapChainImageFormat();
}

VkExtent2D WindowedFrameOutputTarget::getExtent() const
{
    return backendContext.swapChainExtent();
}

VkPresentModeKHR WindowedFrameOutputTarget::getPresentMode() const
{
    return backendContext.presentMode();
}

bool WindowedFrameOutputTarget::requiresRenderFinishedSemaphore() const
{
    return true;
}

VkImageLayout WindowedFrameOutputTarget::getUiInitialLayout() const
{
    return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
}

VkImageLayout WindowedFrameOutputTarget::getUiFinalLayout() const
{
    return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
}

WindowedFrameOutputTarget::WindowedFrameOutputTarget(VulkanBackendContext& backendContext)
    : backendContext(backendContext)
{
}
