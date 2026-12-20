#pragma once

#include <cstddef>
#include <vector>
#include <vulkan/vulkan.h>
#include "FrameResources.h"

class VulkanBackendContext;

class FrameManager
{
    public:
    explicit FrameManager(VulkanBackendContext& backendContext,
                          size_t                frameOutputImageCount,
                          bool                  allocateRenderFinishedSemaphores = true);
    ~FrameManager();
    FrameManager(const FrameManager&)            = delete;
    FrameManager& operator=(const FrameManager&) = delete;

    const FrameResources& getFrame(size_t frameIndex) const;

    VkSemaphore getRenderFinishedSemaphore(size_t imageIndex) const;
    VkFence     getImageFence(size_t imageIndex) const;
    size_t      getImagesInFlightCount() const;
    void        setImageFence(size_t imageIndex, VkFence fence);

    private:
    VulkanBackendContext& backendContext;

    void        releaseResources();
    VkSemaphore createSemaphore();

    std::vector<FrameResources> frames;                   // based per frame
    std::vector<VkSemaphore>    renderFinishedSemaphores; // based on frame output image
    std::vector<VkFence>        imagesInFlight;           // based on frame output image
};
