#pragma once

#include <array>
#include <memory>
#include <vulkan/vulkan.h>

#include "LightingFrameData.h"

class Attachment;
class VulkanBackendContext;

// Shared by the forward lighting descriptors for the lifetime of the backend.
struct ShadowMaps
{
    explicit ShadowMaps(VulkanBackendContext& context);
    ~ShadowMaps();
    ShadowMaps(const ShadowMaps&)            = delete;
    ShadowMaps& operator=(const ShadowMaps&) = delete;

    std::array<std::unique_ptr<Attachment>, gts::rendering::ShadowMapCount> depth;
    VkFormat                                                                format;
    std::array<VkDescriptorImageInfo, gts::rendering::ShadowMapCount>       sampledDepth{};

    private:
    VkDevice  device;
    VkSampler sampler = VK_NULL_HANDLE;
};
