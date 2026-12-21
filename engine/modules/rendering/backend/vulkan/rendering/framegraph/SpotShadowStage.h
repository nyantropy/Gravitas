#pragma once

#include <memory>
#include <vector>
#include <vulkan/vulkan.h>

#include "GtsRenderStage.h"
#include "GtsFrameGraphResource.h"
#include "RenderCommand.h"

class RenderResourceManager;
class VulkanBackendContext;
class VulkanFramebufferSet;
class VulkanPipeline;
class VulkanRenderPass;

class SpotShadowStage final : public GtsRenderStage
{
    public:
    SpotShadowStage(VulkanBackendContext& context, RenderResourceManager& resources, GtsResourceHandle depth);
    ~SpotShadowStage() override;
    void declareResources(GtsFrameGraph& graph) override;
    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    private:
    RenderResourceManager&                resources;
    const GtsResourceHandle               depth;
    std::unique_ptr<VulkanRenderPass>     renderPass;
    std::unique_ptr<VulkanPipeline>       pipeline;
    std::unique_ptr<VulkanFramebufferSet> framebuffers;
    bool                                  cacheValid = false;
    view_id_type                          cachedView = 0;
    glm::mat4                             cachedProjection{1.0f};
    std::vector<ShadowCaster>             cachedCasters;
};
