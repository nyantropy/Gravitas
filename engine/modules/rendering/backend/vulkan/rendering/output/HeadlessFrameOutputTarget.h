#pragma once

#include <memory>
#include <vector>
#include "IFrameOutputTarget.h"

class Attachment;
class VulkanBackendContext;

class HeadlessFrameOutputTarget : public IFrameOutputTarget
{
    public:
    HeadlessFrameOutputTarget(VulkanBackendContext& backendContext,
                              uint32_t              width,
                              uint32_t              height,
                              VkFormat              colorFormat);

    ~HeadlessFrameOutputTarget() override;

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
    VkExtent2D                               extent{};
    VkFormat                                 format = VK_FORMAT_R8G8B8A8_SRGB;
    std::vector<std::unique_ptr<Attachment>> colorAttachments;
    std::vector<VkImage>                     images;
    std::vector<VkImageView>                 imageViews;
};
