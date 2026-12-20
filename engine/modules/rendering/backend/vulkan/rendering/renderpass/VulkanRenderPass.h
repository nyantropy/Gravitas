#pragma once
#include <vulkan/vulkan.h>
class VulkanBackendContext;
struct VulkanRenderPassConfig;
// the recipe for rendering, for now we keep it simple
class VulkanRenderPass
{
    public:
    VulkanRenderPass(VulkanBackendContext& backendContext, const VulkanRenderPassConfig& config);
    ~VulkanRenderPass();
    VulkanRenderPass(const VulkanRenderPass&)            = delete;
    VulkanRenderPass& operator=(const VulkanRenderPass&) = delete;
    VkRenderPass      getRenderPass() const;

    private:
    VulkanBackendContext& backendContext;
    VkRenderPass          renderPass = VK_NULL_HANDLE;
};
