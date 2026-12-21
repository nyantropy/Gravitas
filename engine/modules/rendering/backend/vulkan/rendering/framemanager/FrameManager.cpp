#include "FrameManager.h"
#include "VulkanResult.h"
#include "GraphicsConstants.h"
#include "VulkanBackendContext.h"
#include <algorithm>

FrameManager::FrameManager(VulkanBackendContext& backendContext,
                           size_t                frameOutputImageCount,
                           bool                  allocateRenderFinishedSemaphores)
    : backendContext(backendContext)
{
    try
    {
        // per-frame resources
        frames.resize(GraphicsConstants::MAX_FRAMES_IN_FLIGHT);
        for (auto& frame : frames)
        {
            // allocate a framebuffer
            // This allocation is a command buffer; the original comment is retained.
            VkCommandBufferAllocateInfo allocation{};
            allocation.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocation.commandPool        = backendContext.commandPool();
            allocation.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocation.commandBufferCount = 1;
            requireVulkanSuccess(vkAllocateCommandBuffers(backendContext.device(), &allocation, &frame.commandBuffer),
                                 "failed to allocate frame command buffer");
            // create a fence
            VkFenceCreateInfo fence{};
            fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
            requireVulkanSuccess(vkCreateFence(backendContext.device(), &fence, nullptr, &frame.inFlightFence),
                                 "failed to create frame fence");
            frame.imageAvailableSemaphore = createSemaphore();
        }
        // per-frame-output-image renderFinished semaphores (not needed for headless)
        if (allocateRenderFinishedSemaphores)
        {
            renderFinishedSemaphores.resize(frameOutputImageCount, VK_NULL_HANDLE);
            for (auto& semaphore : renderFinishedSemaphores)
                semaphore = createSemaphore();
        }
        // images in flight can be all null handles
        imagesInFlight.assign(frameOutputImageCount, VK_NULL_HANDLE);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

FrameManager::~FrameManager()
{
    releaseResources();
}

// create a semaphore
VkSemaphore FrameManager::createSemaphore()
{
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkSemaphore semaphore;
    requireVulkanSuccess(vkCreateSemaphore(backendContext.device(), &semaphoreInfo, nullptr, &semaphore),
                         "Failed to create semaphore!");

    return semaphore;
}

// create a fence

// allocate a framebuffer

const FrameResources& FrameManager::waitForFrame(size_t frameIndex)
{
    const FrameResources& frame = frames.at(frameIndex);
    requireVulkanSuccess(vkWaitForFences(backendContext.device(), 1, &frame.inFlightFence, VK_TRUE, UINT64_MAX),
                         "failed to wait for frame fence");

    // The next submission can reuse this fence for a different output image.
    std::replace(imagesInFlight.begin(), imagesInFlight.end(), frame.inFlightFence, VkFence{});
    return frame;
}

VkSemaphore FrameManager::getRenderFinishedSemaphore(size_t imageIndex) const
{
    return renderFinishedSemaphores[imageIndex];
}

VkFence FrameManager::getImageFence(size_t imageIndex) const
{
    return imagesInFlight.at(imageIndex);
}

void FrameManager::setImageFence(size_t imageIndex, VkFence fence)
{
    imagesInFlight.at(imageIndex) = fence;
}

void FrameManager::releaseResources()
{
    for (auto& frame : frames)
    {
        if (frame.commandBuffer != VK_NULL_HANDLE)
            vkFreeCommandBuffers(backendContext.device(), backendContext.commandPool(), 1, &frame.commandBuffer);
        if (frame.inFlightFence != VK_NULL_HANDLE)
            vkDestroyFence(backendContext.device(), frame.inFlightFence, nullptr);
        if (frame.imageAvailableSemaphore != VK_NULL_HANDLE)
            vkDestroySemaphore(backendContext.device(), frame.imageAvailableSemaphore, nullptr);
    }

    for (VkSemaphore sem : renderFinishedSemaphores)
    {
        if (sem != VK_NULL_HANDLE)
            vkDestroySemaphore(backendContext.device(), sem, nullptr);
    }
}
