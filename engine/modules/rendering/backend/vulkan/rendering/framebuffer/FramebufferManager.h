#pragma once
#include <memory>
#include <vector>
#include <vulkan/vulkan.h>
class VulkanBackendContext;
class VulkanFramebufferSet;
struct FramebufferManagerConfig;
class FramebufferManager
{
    public:
    FramebufferManager(VulkanBackendContext& backendContext, const FramebufferManagerConfig& config);
    ~FramebufferManager();
    const std::vector<VkFramebuffer>& getFramebuffers() const;

    private:
    std::unique_ptr<VulkanFramebufferSet> framebuffers;
};
