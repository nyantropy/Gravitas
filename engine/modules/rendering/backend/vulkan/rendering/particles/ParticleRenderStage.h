#pragma once
#include "GlmConfig.h"
#include "GtsFrameGraph.h"
#include "GtsRenderStage.h"
#include "VulkanDynamicBuffer.h"
#include <cstdint>
#include <memory>
#include <vector>
class VulkanBackendContext;
class DescriptorSetManager;
class RenderResourceManager;
class VulkanRenderPass;
class VulkanPipeline;
class FramebufferManager;
class ParticleRenderStage : public GtsRenderStage
{
    struct ParticleGpuInstance
    {
        glm::vec4 positionSize = {0.0f, 0.0f, 0.0f, 1.0f};
        glm::vec4 color        = {1.0f, 1.0f, 1.0f, 1.0f};
        glm::vec4 uvRect       = {0.0f, 0.0f, 1.0f, 1.0f};
        glm::vec4 rotationPad  = {0.0f, 0.0f, 0.0f, 0.0f};
        glm::vec4 shapeData    = {1.0f, 0.0f, 0.0f, 0.0f};
    };

    struct ParticleMeshGpuInstance
    {
        glm::mat4 modelMatrix = glm::mat4(1.0f);
        glm::vec4 color       = {1.0f, 1.0f, 1.0f, 1.0f};
        glm::vec4 uvTransform = {1.0f, 1.0f, 0.0f, 0.0f};
    };

    public:
    enum class DataSource
    {
        RuntimeWorld,
        EditorPreview
    };
    ParticleRenderStage(RenderResourceManager&          resources,
                        VulkanBackendContext&           backendContext,
                        DescriptorSetManager&           descriptorSetManager,
                        const std::vector<VkImageView>& colorImageViews,
                        uint32_t                        framebufferCount,
                        VkFormat                        colorFormat,
                        VkExtent2D                      renderExtent,
                        VkImageView                     depthImageView,
                        VkFormat                        depthFormat,
                        GtsResourceHandle               outputHandle,
                        GtsResourceHandle               depthHandle,
                        VkImageLayout                   colorInitialLayout,
                        VkImageLayout                   colorFinalLayout,
                        DataSource                      dataSource = DataSource::RuntimeWorld);
    ~ParticleRenderStage() override;
    void     declareResources(GtsFrameGraph& graph) override;
    void     record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame) override;
    uint32_t getLastParticleCount() const;
    uint32_t getLastDrawCalls() const;

    private:
    void                                releaseDepthResources();
    std::unique_ptr<VulkanRenderPass>   renderPass;
    std::unique_ptr<VulkanPipeline>     pipelineAlpha;
    std::unique_ptr<VulkanPipeline>     pipelineAdditive;
    std::unique_ptr<VulkanPipeline>     pipelineMeshAlpha;
    std::unique_ptr<VulkanPipeline>     pipelineMeshAdditive;
    std::unique_ptr<FramebufferManager> framebuffers;
    std::vector<VkDescriptorSet>        depthDescriptorSets;
    RenderResourceManager&              resources;
    VulkanBackendContext&               backendContext;
    DescriptorSetManager&               descriptorSetManager;
    VkExtent2D                          renderExtent{1, 1};
    GtsResourceHandle                   outputHandle;
    GtsResourceHandle                   depthHandle;
    VkImageLayout                       colorFinalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    DataSource                          dataSource       = DataSource::RuntimeWorld;
    VkSampler                           depthSampler     = VK_NULL_HANDLE;

    VulkanDynamicBuffer                  instanceBuffer;
    VulkanDynamicBuffer                  meshInstanceBuffer;
    std::vector<ParticleGpuInstance>     uploadScratch;
    std::vector<ParticleMeshGpuInstance> meshUploadScratch;
    uint32_t                             lastParticleCount = 0;
    uint32_t                             lastDrawCalls     = 0;
};
