#pragma once

#include <memory>
#include <optional>
#include <vector>
#include <vulkan/vulkan.h>
#include "GtsRenderStage.h"
#include "GtsFrameGraphResource.h"

class Attachment;
class VulkanRenderPass;
class VulkanPipeline;
class FramebufferManager;
class VulkanBackendContext;
class DescriptorSetManager;

class SceneOutputStage : public GtsRenderStage
{
    public:
    struct Image
    {
        const Attachment& attachment;
        GtsResourceHandle handle;
    };

    struct Target
    {
        VkFormat          format;
        GtsResourceHandle handle;
        VkImageLayout     finalLayout;
        const Attachment* bloomTarget = nullptr;
    };

    SceneOutputStage(VulkanBackendContext& backendContext,
                     DescriptorSetManager& descriptorSetManager,
                     Image                 scene,
                     Target                target,
                     std::optional<Image>  bloom = std::nullopt);

    ~SceneOutputStage() override;

    void declareResources(GtsFrameGraph& graph) override;

    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    private:
    struct SceneOutputPushConstants
    {
        float sourceX       = 0.0f;
        float sourceY       = 0.0f;
        float sourceWidth   = 1.0f;
        float sourceHeight  = 1.0f;
        float exposure      = 0.0f;
        float bloomStrength = 0.0f;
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

    VkExtent2D        outputExtent;
    GtsResourceHandle bloomHandle;
    bool              bloomPrefilter;

    void releaseResources();
};
