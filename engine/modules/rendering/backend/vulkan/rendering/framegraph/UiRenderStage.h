#pragma once

#include <memory>
#include <cstdint>
#include <vulkan/vulkan.h>
#include "GlmConfig.h"
#include "GtsRenderStage.h"
#include "GtsFrameGraphResource.h"
#include "ResourceTypes.h"
#include "UiCommand.h"
#include "VulkanDynamicBuffer.h"

class VulkanRenderPass;
class VulkanPipeline;
class FramebufferManager;
class RenderResourceManager;
class VulkanBackendContext;
class DescriptorSetManager;
class GtsDebugOverlay;
struct GtsFrameStats;

// UI primitive render stage.
// Renders textured quads (images, sprites, glyphs) and colored quads over the 3D scene.
// Receives a UiCommandBuffer from the blackboard — populated from the retained
// engine UI system. The debug overlay is appended here.
// directly from the GtsFrameStats pointer before upload.
//
// Composites over the scene by reading the swapchain in PRESENT_SRC_KHR
// and writing it back to the same layout.
class UiRenderStage : public GtsRenderStage
{
    private:
    struct UiPushConstants
    {
        glm::mat4 proj;
        float     useTexture = 0.0f;
    };

    public:
    UiRenderStage(RenderResourceManager& resources,
                  VulkanBackendContext&  backendContext,
                  DescriptorSetManager&  descriptorSetManager,
                  GtsResourceHandle      outputHandle,
                  GtsFrameStats&         frameStats,
                  bool                   debugEnabledByDefault,
                  VkImageLayout          colorInitialLayout,
                  VkImageLayout          colorFinalLayout,
                  GtsResourceHandle      previewSampleHandle = GTS_INVALID_RESOURCE);

    ~UiRenderStage() override;
    GtsDebugOverlay& getDebugOverlay();

    void declareResources(GtsFrameGraph& graph) override;

    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    private:
    std::unique_ptr<VulkanRenderPass>   renderPass;
    std::unique_ptr<VulkanPipeline>     pipeline;
    std::unique_ptr<FramebufferManager> framebuffers;
    RenderResourceManager&              resources;
    VulkanBackendContext&               backendContext;
    DescriptorSetManager&               descriptorSetManager;
    GtsResourceHandle                   outputHandle;
    texture_id_type                     fallbackTextureID = 0;
    GtsFrameStats&                      frameStats;
    std::unique_ptr<GtsDebugOverlay>    debugOverlay;
    UiCommandBuffer                     overlayScratch;
    VkImageLayout                       colorInitialLayout  = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkImageLayout                       colorFinalLayout    = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    GtsResourceHandle                   previewSampleHandle = GTS_INVALID_RESOURCE;

    // Dynamic buffers — host-visible, persistently mapped, resized on demand.
    static constexpr uint32_t INITIAL_VERTEX_CAP = 1024;
    static constexpr uint32_t INITIAL_INDEX_CAP  = 2048;

    VulkanDynamicBuffer vertexBuffer;
    VulkanDynamicBuffer indexBuffer;
};
