#pragma once

#include <array>
#include <memory>
#include <vector>
#include <vulkan/vulkan.h>

#include "LightingFrameData.h"

#include "GtsRenderStage.h"
#include "GtsFrameGraphResource.h"
#include "RenderCommand.h"
#include "VulkanModelFrame.h"

class RenderResourceManager;
class VulkanBackendContext;
class VulkanFramebufferSet;
class VulkanPipeline;
class VulkanRenderPass;

class ShadowStage final : public GtsRenderStage
{
    public:
    ShadowStage(VulkanBackendContext&                                         context,
                RenderResourceManager&                                        resources,
                std::array<GtsResourceHandle, gts::rendering::ShadowMapCount> depth);
    ~ShadowStage() override;
    void declareResources(GtsFrameGraph& graph) override;
    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    private:
    struct Target
    {
        std::unique_ptr<VulkanFramebufferSet> framebuffers;
        bool                                  cacheValid = false;
        uint32_t                              resolutionDivisor = 0;
        view_id_type                          cachedView = 0;
        std::vector<ShadowFace>               cachedFaces;
        std::vector<VulkanRigidCaster>        cachedModels;
    };

    RenderResourceManager&                                              resources;
    const std::array<GtsResourceHandle, gts::rendering::ShadowMapCount> depth;
    std::unique_ptr<VulkanRenderPass>                                   renderPass;
    std::unique_ptr<VulkanPipeline>                                     pipeline;
    std::array<Target, gts::rendering::ShadowMapCount>                  targets;
};
