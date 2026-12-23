#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <vulkan/vulkan.h>

class Attachment;
class DescriptorSetManager;
class VulkanBackendContext;
class VulkanPipeline;
class VulkanRenderPass;
struct MaterialFrameState;
struct RenderViewportRect;

// Owned by one scene view. Both scene attachments return to their declared layouts
// before leaving the stage, including when rendering directly to a swapchain.
class WaterPass
{
    public:
    WaterPass(VulkanBackendContext& context,
              DescriptorSetManager& descriptors,
              VkExtent2D            extent,
              VkFormat              colorFormat,
              VkFormat              depthFormat,
              VkImageLayout         colorLayout);
    ~WaterPass();
    WaterPass(const WaterPass&)            = delete;
    WaterPass& operator=(const WaterPass&) = delete;

    void            begin(VkCommandBuffer           cmd,
                          VkRenderPassBeginInfo     pass,
                          VkImage                   color,
                          VkImage                   depth,
                          const RenderViewportRect& viewport) const;
    VulkanPipeline& pipeline(bool doubleSided) const;
    void            bindView(VkCommandBuffer           cmd,
                             uint32_t                  frame,
                             VkDescriptorSet           camera,
                             VkDescriptorSet           objects,
                             const RenderViewportRect& viewport,
                             float                     seconds) const;
    void            bindMaterial(VkCommandBuffer cmd, const MaterialFrameState& material) const;

    private:
    VulkanBackendContext&             context;
    DescriptorSetManager&             descriptors;
    VkImageLayout                     colorLayout;
    VkImageAspectFlags                depthAspects;
    std::unique_ptr<Attachment>       sceneColor;
    std::unique_ptr<Attachment>       sceneDepth;
    std::unique_ptr<VulkanRenderPass> continuation;
    std::unique_ptr<VulkanPipeline>   surface;
    std::unique_ptr<VulkanPipeline>   sheet;
    VkSampler                         sampler = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet>      sceneSets;
};
