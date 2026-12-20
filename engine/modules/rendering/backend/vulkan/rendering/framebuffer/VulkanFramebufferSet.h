#pragma once
#include <vulkan/vulkan.h>
#include <vector>
class VulkanBackendContext;
struct VulkanFramebufferSetConfig;
// designed as a "set" of framebuffers, since we almost always end up with multiple framebuffers anyway
class VulkanFramebufferSet
{
    public:
    VulkanFramebufferSet(VulkanBackendContext& backendContext, const VulkanFramebufferSetConfig& config);
    ~VulkanFramebufferSet();
    VulkanFramebufferSet(const VulkanFramebufferSet&)                        = delete;
    VulkanFramebufferSet&             operator=(const VulkanFramebufferSet&) = delete;
    const std::vector<VkFramebuffer>& getFramebuffers() const;

    private:
    void                       releaseFramebuffers();
    VulkanBackendContext&      backendContext;
    std::vector<VkFramebuffer> framebuffers;
};
