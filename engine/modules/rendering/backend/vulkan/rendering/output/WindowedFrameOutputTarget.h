#pragma once

#include "IFrameOutputTarget.h"

class VulkanBackendContext;

class WindowedFrameOutputTarget : public IFrameOutputTarget
{
    public:
    explicit WindowedFrameOutputTarget(VulkanBackendContext& backendContext);

    FrameOutputBeginResult beginFrame(uint32_t currentFrame, VkSemaphore imageAvailableSemaphore) override;

    bool endFrame(uint32_t imageIndex, VkSemaphore renderFinishedSemaphore) override;

    const std::vector<VkImage>&     getImages() const override;
    const std::vector<VkImageView>& getImageViews() const override;
    VkFormat                        getFormat() const override;
    VkExtent2D                      getExtent() const override;
    VkPresentModeKHR                getPresentMode() const override;
    bool                            requiresRenderFinishedSemaphore() const override;
    VkImageLayout                   getUiInitialLayout() const override;
    VkImageLayout                   getUiFinalLayout() const override;

    private:
    VulkanBackendContext& backendContext;
};
