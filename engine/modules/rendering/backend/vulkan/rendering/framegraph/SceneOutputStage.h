#pragma once

#include <memory>
#include <vector>
#include <vulkan/vulkan.h>
#include "GtsRenderStage.h"
#include "GtsFrameGraphResource.h"
#include "RenderViewport.h"

class VulkanRenderPass;
class VulkanPipeline;
class FramebufferManager;
class VulkanBackendContext;
class DescriptorSetManager;

class SceneOutputStage : public GtsRenderStage
{
    public:
    SceneOutputStage(VulkanBackendContext& backendContext,
                     DescriptorSetManager& descriptorSetManager,
                     VkImageView           sourceImageView,
                     VkExtent2D            sourceExtent,
                     VkFormat              outputFormat,
                     GtsResourceHandle     sourceHandle,
                     GtsResourceHandle     outputHandle,
                     VkImageLayout         outputFinalLayout,
                     bool                  toneMap);

    ~SceneOutputStage() override;

    void declareResources(GtsFrameGraph& graph) override;

    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    private:
    struct SceneOutputPushConstants
    {
        float sourceX      = 0.0f;
        float sourceY      = 0.0f;
        float sourceWidth  = 1.0f;
        float sourceHeight = 1.0f;
        float exposure     = 0.0f;
    };

    std::unique_ptr<VulkanRenderPass>   renderPass;
    std::unique_ptr<VulkanPipeline>     pipeline;
    std::unique_ptr<FramebufferManager> framebuffers;
    std::vector<VkDescriptorSet>        sourceDescriptorSets;
    VkSampler                           sourceSampler = VK_NULL_HANDLE;
    VulkanBackendContext&               backendContext;
    DescriptorSetManager&               descriptorSetManager;
    VkExtent2D                          sourceExtent{1, 1};
    GtsResourceHandle                   sourceHandle;
    GtsResourceHandle                   outputHandle;
    VkImageLayout                       outputFinalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    const bool toneMap;

    void releaseResources();
};
