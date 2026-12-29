#pragma once
#include "Appearance.h"
#include "ScenePassInputs.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>
#include <vulkan/vulkan.h>
#include "GtsRenderStage.h"
#include "GtsFrameGraphResource.h"
#include "GraphicsConstants.h"
#include "LightingFrameData.h"
#include "RenderCommand.h"
#include "MaterialTypes.h"
#include "RenderViewport.h"
#include "VulkanSceneMaterialPushConstants.h"

struct SceneAnimationTime
{
    float seconds;
};

class WaterPass;
class PointLightGrid;
class VulkanRenderPass;
class VulkanPipeline;
class FramebufferManager;
class VulkanSkinnedSceneRenderer;
class VulkanModelStaticDraws;
struct VulkanModelFrame;
struct GtsModelFrameData;
class RenderResourceManager;
namespace gts
{
    class JobSystem;
}
class VulkanBackendContext;
class DescriptorSetManager;
struct MeshResource;

class SceneRenderStage : public GtsRenderStage
{
    using ScenePushConstants = VulkanSceneMaterialPushConstants;

    public:
    SceneRenderStage(RenderResourceManager&                                        resources,
                     gts::JobSystem&                                                   threadPool,
                     VulkanBackendContext&                                         backendContext,
                     DescriptorSetManager&                                         descriptorSetManager,
                     const std::vector<VkImageView>&                               colorImageViews,
                     uint32_t                                                      framebufferCount,
                     VkFormat                                                      colorFormat,
                     VkExtent2D                                                    renderExtent,
                     VkImageView                                                   depthImageView,
                     VkFormat                                                      depthFormat,
                     GtsResourceHandle                                             outputHandle,
                     GtsResourceHandle                                             depthHandle,
                     std::array<GtsResourceHandle, gts::rendering::ShadowMapCount> shadowHandles,
                     VkImageLayout                                                 colorFinalLayout,
                     SceneSource dataSource = SceneSource::RuntimeWorld);

    ~SceneRenderStage();

    VulkanModelFrame prepareModels(const GtsModelFrameData&          models,
                                   const std::vector<RenderCommand>& commands,
                                   const MaterialFrameData&          materials,
                                   uint32_t                          frame);
    void             declareResources(GtsFrameGraph& graph) override;

    void record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;

    uint32_t getLastTriangleCount() const;

    uint32_t getLastDrawCalls() const;

    uint32_t getLastPipelineSwitches() const;

    uint32_t getLastPipelineBinds() const;

    uint32_t getLastDescriptorBinds() const;

    uint32_t getLastTextureSwitches() const;

    uint32_t getLastBatchCacheHit() const;

    uint32_t getLastBatchCacheMiss() const;

    uint32_t getLastPreparedBatchCount() const;

    uint32_t getLastInstanceSlotCount() const;

    private:
    struct PreparedBatch
    {
        mesh_id_type                        meshID = 0;
        MaterialGpuHandle                   materialGpu;
        MaterialVariantKey                  variantKey{};
        RenderQueue                         renderQueue = RenderQueue::Opaque;
        MaterialFrameState                  material{};
        gts::assets::MaterialColorSource colorSource = gts::assets::MaterialColorSource::Combined;
        uint32_t                            firstIndex            = 0;
        uint32_t                            indexCount            = 0;
        uint32_t                            instanceOffset        = 0;
        uint32_t                            instanceCount         = 0;
        const MeshResource*                 mesh                  = nullptr;
        const std::vector<VkDescriptorSet>* materialTextureSets   = nullptr;
        bool                                litCompatible         = true;
        bool                                normalMapCompatible   = true;
        MaterialFeatureFlags                effectiveFeatureFlags = MaterialFeatureFlags::None;
    };

    struct BatchRange
    {
        uint32_t start = 0;
        uint32_t end   = 0;
    };

    struct ChunkStats
    {
        uint32_t triangles        = 0;
        uint32_t drawCalls        = 0;
        uint32_t pipelineBinds    = 0;
        uint32_t descriptorBinds  = 0;
        uint32_t pipelineSwitches = 0;
        uint32_t textureSwitches  = 0;
    };

    struct GlobalDescriptorSets
    {
        VkDescriptorSet camera      = VK_NULL_HANDLE;
        VkDescriptorSet object      = VK_NULL_HANDLE;
        VkDescriptorSet environment = VK_NULL_HANDLE;
    };

    struct BatchCacheKey
    {
        uint64_t commandHash   = 0;
        uint64_t materialHash  = 0;
        uint32_t commandCount  = 0;
        uint32_t materialCount = 0;

        bool operator==(const BatchCacheKey&) const = default;
    };

    static constexpr uint32_t PARALLEL_RECORDING_THRESHOLD = 64;

    std::unique_ptr<WaterPass> waterPass;
    VkFormat                   sceneFormat;
    VkFormat                   sceneDepthFormat;
    // The first pass ends before water. Transparent batches follow it in the load pass.
    uint32_t firstWater = 0;
    uint32_t waterEnd   = 0;

    std::unique_ptr<PointLightGrid>             pointLightGrid;
    std::unique_ptr<VulkanRenderPass>           renderPass;
    std::unique_ptr<VulkanSkinnedSceneRenderer> skinnedRenderer;
    std::unique_ptr<VulkanModelStaticDraws>     staticModelDraws;
    std::unique_ptr<VulkanPipeline>             pipeline;
    std::unique_ptr<VulkanPipeline>             pipelineDoubleSided;
    std::unique_ptr<VulkanPipeline>             pipelineAlphaNoDepth;
    std::unique_ptr<VulkanPipeline>             pipelineAlphaNoDepthDoubleSided;
    std::unique_ptr<VulkanPipeline>             pipelineAdditiveNoDepth;
    std::unique_ptr<VulkanPipeline>             pipelineAdditiveNoDepthDoubleSided;
    std::unique_ptr<VulkanPipeline>             pipelineLit;
    std::unique_ptr<VulkanPipeline>             pipelineLitDoubleSided;
    std::unique_ptr<VulkanPipeline>             pipelineLitAlphaNoDepth;
    std::unique_ptr<VulkanPipeline>             pipelineLitAlphaNoDepthDoubleSided;
    std::unique_ptr<VulkanPipeline>             pipelineLitAdditiveNoDepth;
    std::unique_ptr<VulkanPipeline>             pipelineLitAdditiveNoDepthDoubleSided;
    std::unique_ptr<FramebufferManager>         framebuffers;
    RenderResourceManager&                      resources;
    gts::JobSystem&                                 threadPool;
    VulkanBackendContext&                       backendContext;
    DescriptorSetManager&                       descriptorSetManager;
    VkExtent2D                                  renderExtent{1, 1};
    GtsResourceHandle                           outputHandle;
    GtsResourceHandle                           depthHandle;
    std::array<GtsResourceHandle, gts::rendering::ShadowMapCount> shadowHandles;
    VkImageLayout                               colorFinalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    SceneSource                                                   dataSource       = SceneSource::RuntimeWorld;

    std::array<VkBuffer, GraphicsConstants::MAX_FRAMES_IN_FLIGHT>       instanceBuffers{};
    std::array<VkDeviceMemory, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> instanceBufferMemory{};
    std::array<void*, GraphicsConstants::MAX_FRAMES_IN_FLIGHT>          instanceBufferMapped{};

    uint32_t lastTriangleCount      = 0;
    uint32_t lastDrawCalls          = 0;
    uint32_t lastPipelineBinds      = 0;
    uint32_t lastDescriptorBinds    = 0;
    uint32_t lastPipelineSwitches   = 0;
    uint32_t lastTextureSwitches    = 0;
    uint32_t lastPreparedBatchCount = 0;
    uint32_t lastInstanceSlotCount  = 0;
    bool     lastBatchCacheHit      = false;
    bool     lastBatchCacheMiss     = false;

    uint32_t                                  maxRecordingSlots = 1;
    std::vector<std::vector<VkCommandPool>>   secondaryCommandPools;
    std::vector<std::vector<VkCommandBuffer>> secondaryCommandBuffers;
    std::vector<PreparedBatch>                preparedBatches;
    std::vector<uint32_t>                     cachedInstanceSlots;
    BatchCacheKey                             cachedBatchKey{};
    std::vector<BatchRange>                   chunkRanges;
    std::vector<VkCommandBuffer>              secondaryExecutionBuffers;
    std::vector<ChunkStats>                   chunkStats;
    bool                                      batchCacheValid                = false;
    bool                                      litFallbackWarningLogged       = false;
    bool                                      normalMapFallbackWarningLogged = false;

    VkRenderPassBeginInfo makeRenderPassBeginInfo(uint32_t imageIndex, std::array<VkClearValue, 2>& clearValues) const;

    void setViewportAndScissor(VkCommandBuffer cmd, const RenderViewportRect& viewportRect) const;

    static void hashCombine(uint64_t& hash, uint64_t value);

    static void hashVec4(uint64_t& hash, const glm::vec4& value);

    static void hashMaterialHandle(uint64_t& hash, MaterialInstanceHandle handle);

    static void hashMaterialGpuHandle(uint64_t& hash, MaterialGpuHandle handle);

    void prepareBatches(const std::vector<RenderCommand>& renderList,
                        const MaterialFrameData&          materialFrameData,
                        uint32_t                          currentFrame);

    void            releaseRecordingResources();
    VulkanPipeline* selectPipeline(const PreparedBatch& batch) const;

    GlobalDescriptorSets resolveGlobalDescriptorSets(uint32_t currentFrame, view_id_type cameraViewID) const;

    void bindGlobalDescriptorSets(VkCommandBuffer cmd, const GlobalDescriptorSets& globalSets, ChunkStats& stats) const;

    void recordBatchRange(
        VkCommandBuffer cmd, uint32_t currentFrame, uint32_t batchStart, uint32_t batchEnd, ChunkStats& stats) const;

    void aggregateChunkStats(uint32_t chunkCount);

    uint32_t buildChunkRanges();

    void beginSecondaryCommandBuffer(VkCommandBuffer cmd, uint32_t imageIndex) const;

    void recordInline(VkCommandBuffer                   cmd,
                      uint32_t                          imageIndex,
                      uint32_t                          currentFrame,
                      const std::vector<RenderCommand>& renderList,
                      const RenderViewportRect&         viewport);

    void recordParallel(VkCommandBuffer                   cmd,
                        uint32_t                          imageIndex,
                        uint32_t                          currentFrame,
                        const std::vector<RenderCommand>& renderList,
                        const RenderViewportRect&         viewport);
};
