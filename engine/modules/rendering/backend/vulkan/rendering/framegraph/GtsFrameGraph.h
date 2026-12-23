#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <vector>
#include <vulkan/vulkan.h>
#include "GtsFrameGraphResource.h"

class GtsRenderStage;
class VulkanTimestampManager;

struct GtsFrameGraphCpuMetrics
{
    float totalCpuMs                       = 0.0f;
    float barrierCpuMs                     = 0.0f;
    float sceneRecordCpuMs                 = 0.0f;
    float particleRecordCpuMs              = 0.0f;
    float uiRecordCpuMs                    = 0.0f;
    float editorPreviewSceneRecordCpuMs    = 0.0f;
    float editorPreviewParticleRecordCpuMs = 0.0f;
    float upscaleRecordCpuMs               = 0.0f;
    float otherRecordCpuMs                 = 0.0f;
};

class GtsFrameGraph
{
    public:
    GtsFrameGraph();

    // ── Resource registration (call before compile) ───────────────────────

    // Import a persistent external resource.
    GtsResourceHandle importResource(VkImage image, VkImageAspectFlags aspectMask, VkImageLayout initialLayout);

    // Declare a transient resource (temporary render target).
    // The graph allocates and frees its Vulkan memory.
    // Transient allocation is removed; the graph now borrows existing images only.

    // ── Swapchain handle management ───────────────────────────────────────

    // Register a per-image swapchain handle so the graph can resolve the
    // correct VkImage for the current frame's imageIndex.
    void              registerSwapchainHandle(uint32_t imageIndex, GtsResourceHandle handle);
    GtsResourceHandle getSwapchainHandle(uint32_t imageIndex) const;

    // ── Stage registration (call before compile) ──────────────────────────

    void addStage(std::unique_ptr<GtsRenderStage> stage);

    // ── Resource access declaration (called from GtsRenderStage::declareResources) ──

    void declareRead(GtsRenderStage&      stage,
                     GtsResourceHandle    handle,
                     VkPipelineStageFlags stageMask,
                     VkAccessFlags        accessMask,
                     VkImageLayout        expectedLayout);

    void declareWrite(GtsRenderStage&      stage,
                      GtsResourceHandle    handle,
                      VkPipelineStageFlags stageMask,
                      VkAccessFlags        accessMask,
                      VkImageLayout        requiredLayout);

    // ── Data blackboard (call before execute each frame) ──────────────────

    // Register a data pointer for the current frame.
    template <typename T> void provideData(const T& data)
    {
        dataBlackboard[std::type_index(typeid(T))] = static_cast<const void*>(&data);
    }

    // Retrieve previously provided data. Throws if not provided.
    template <typename T> const T& getData() const
    {
        const auto it = dataBlackboard.find(std::type_index(typeid(T)));
        if (it == dataBlackboard.end())
            throw std::runtime_error(std::string("GtsFrameGraph: data not provided for type: ") + typeid(T).name());
        return *static_cast<const T*>(it->second);
    }

    // Declare that a stage depends on data of type T (informational).
    // Data-type requests were informational only; consumers retrieve supplied frame data in record().

    // ── Resource accessors (call from GtsRenderStage::record) ────────────

    VkImage image(GtsResourceHandle handle, uint32_t imageIndex) const;

    // ── Compile ───────────────────────────────────────────────────────────

    // Frees transient resources and destroys all stages.
    // Only stage ownership remains; imported images stay with their resource owners.
    ~GtsFrameGraph();

    // Must be called once after all stages and resources are registered.
    // Calls declareResources() on every stage, topologically sorts by
    // resource dependency, determines barrier insertion points, and
    // allocates transient resource memory.
    // Compilation now plans accesses/barriers for imported images only.
    void compile();

    // ── Execute ───────────────────────────────────────────────────────────

    // Called every frame. Records all stages into cmd in compiled order,
    // inserting pipeline barriers between stages as needed.
    void                           execute(VkCommandBuffer cmd, uint32_t imageIndex, uint32_t currentFrame);
    void                           setTimestampManager(VulkanTimestampManager* manager);
    const GtsFrameGraphCpuMetrics& getLastCpuMetrics() const;

    // ── Cleanup ───────────────────────────────────────────────────────────

    void clear();

    private:
    // ── Internal types ────────────────────────────────────────────────────

    struct StageAccess
    {
        GtsRenderStage*   stage;
        GtsResourceHandle resource;
        GtsResourceAccess access;
        bool              isWrite;
    };

    struct BarrierPoint
    {
        GtsResourceHandle    handle;
        VkImageLayout        newLayout;
        VkPipelineStageFlags srcStageMask;
        VkAccessFlags        srcAccessMask;
        VkPipelineStageFlags dstStageMask;
        VkAccessFlags        dstAccessMask;
        uint32_t             stageIndex; // inserted before compiledOrder[stageIndex]
    };

    // ── Data ──────────────────────────────────────────────────────────────

    std::vector<GtsFrameGraphResource>               resources;
    std::vector<GtsResourceHandle>                   swapchainHandles;
    std::vector<std::unique_ptr<GtsRenderStage>>     stages;
    std::vector<StageAccess>                         accesses;
    std::vector<uint32_t>                            compiledOrder;
    std::vector<BarrierPoint>                        barriers;
    std::unordered_map<std::type_index, const void*> dataBlackboard;
    VulkanTimestampManager*                          timestampManager = nullptr;
    GtsFrameGraphCpuMetrics                          lastCpuMetrics;
    bool                                             compiled = false;

    // ── Internal helpers ──────────────────────────────────────────────────

    // Remap a swapchain representative handle to the current frame's image handle.
    GtsResourceHandle resolveHandle(GtsResourceHandle handle, uint32_t imageIndex) const;
};
