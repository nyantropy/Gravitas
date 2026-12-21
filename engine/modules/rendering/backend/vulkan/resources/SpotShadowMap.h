#pragma once

#include <memory>
#include <vulkan/vulkan.h>

class Attachment;
class VulkanBackendContext;

// Shared by the forward lighting descriptors for the lifetime of the backend.
struct SpotShadowMap
{
    explicit SpotShadowMap(VulkanBackendContext& context);
    ~SpotShadowMap();
    SpotShadowMap(const SpotShadowMap&)            = delete;
    SpotShadowMap& operator=(const SpotShadowMap&) = delete;

    std::unique_ptr<Attachment> depth;
    VkFormat                    format;
    VkDescriptorImageInfo       sampledDepth{};

    private:
    VkDevice device;
};
