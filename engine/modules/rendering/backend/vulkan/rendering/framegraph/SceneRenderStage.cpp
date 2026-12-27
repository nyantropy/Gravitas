#include "SceneRenderStage.h"
#include "WaterPass.h"
#include <bit>
#include "VulkanResult.h"
#include "CameraBufferResource.h"
#include "CameraUBO.h"
#include "PointLightGrid.h"
#include "MeshResource.h"
#include "QueueFamilyIndices.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>
#include <vulkan/vulkan.h>
#include "threading/ThreadPool.h"
#include "GtsFrameGraph.h"
#include "GtsRenderStage.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "FramebufferManager.h"
#include "FramebufferManagerConfig.h"
#include "RenderResourceManager.h"
#include "RenderCommand.h"
#include "RenderViewport.h"
#include "ObjectUBO.h"
#include "GraphicsConstants.h"
#include "BufferUtil.h"
#include "DescriptorSetManager.h"
#include "EditorPreviewRenderData.h"
#include "VulkanBackendContext.h"
#include "VulkanSceneMaterialPushConstants.h"
#include "../skinning/VulkanSkinnedSceneRenderer.h"
#include "VulkanModelStaticDraws.h"
#include "VulkanModelFrame.h"

SceneRenderStage::SceneRenderStage(RenderResourceManager&          resources,
                                   ThreadPool&                     threadPool,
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
                                   std::array<GtsResourceHandle, gts::rendering::ShadowMapCount> shadowHandles,
                                   VkImageLayout                   colorFinalLayout,
                                   DataSource                      dataSource)
    : GtsRenderStage(dataSource == DataSource::EditorPreview ? "EditorPreviewSceneRenderStage" : "SceneRenderStage"),
      sceneFormat(colorFormat), sceneDepthFormat(depthFormat), resources(resources), threadPool(threadPool),
      backendContext(backendContext), descriptorSetManager(descriptorSetManager), renderExtent(renderExtent),
      outputHandle(outputHandle), depthHandle(depthHandle), shadowHandles(shadowHandles),
      colorFinalLayout(colorFinalLayout), dataSource(dataSource)
{
    try
    {

        VulkanRenderPassConfig rpConfig;
        rpConfig.colorFormat      = colorFormat;
        rpConfig.depthFormat      = depthFormat;
        rpConfig.depthStoreOp     = VK_ATTACHMENT_STORE_OP_STORE;
        rpConfig.colorFinalLayout = colorFinalLayout;
        renderPass                = std::make_unique<VulkanRenderPass>(backendContext, rpConfig);

        VkVertexInputBindingDescription instanceBinding{};
        instanceBinding.binding   = 1;
        instanceBinding.stride    = sizeof(uint32_t);
        instanceBinding.inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;

        VkVertexInputAttributeDescription instanceAttr{};
        instanceAttr.binding  = 1;
        instanceAttr.location = 5;
        instanceAttr.format   = VK_FORMAT_R32_UINT;
        instanceAttr.offset   = 0;

        VulkanPipelineConfig pConfig;
        pConfig.vertexShaderPath   = GraphicsConstants::V_SHADER_PATH;
        pConfig.fragmentShaderPath = GraphicsConstants::F_SHADER_PATH;
        pConfig.vkRenderPass       = renderPass->getRenderPass();
        pConfig.pushConstantSize   = sizeof(ScenePushConstants);
        pConfig.vertexBindings.push_back(instanceBinding);
        pConfig.vertexAttributes.push_back(instanceAttr);
        pipeline = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfig);

        VulkanPipelineConfig pConfigDS = pConfig;
        pConfigDS.cullMode             = VK_CULL_MODE_NONE;
        pipelineDoubleSided = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfigDS);

        VulkanPipelineConfig pConfigAlphaNoDepth = pConfig;
        pConfigAlphaNoDepth.depthWriteEnable     = false;
        pipelineAlphaNoDepth =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfigAlphaNoDepth);

        VulkanPipelineConfig pConfigAlphaNoDepthDS = pConfigAlphaNoDepth;
        pConfigAlphaNoDepthDS.cullMode             = VK_CULL_MODE_NONE;
        pipelineAlphaNoDepthDoubleSided =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfigAlphaNoDepthDS);

        VulkanPipelineConfig pConfigAdditiveNoDepth = pConfigAlphaNoDepth;
        pConfigAdditiveNoDepth.srcColorBlendFactor  = VK_BLEND_FACTOR_SRC_ALPHA;
        pConfigAdditiveNoDepth.dstColorBlendFactor  = VK_BLEND_FACTOR_ONE;
        pConfigAdditiveNoDepth.srcAlphaBlendFactor  = VK_BLEND_FACTOR_ONE;
        pConfigAdditiveNoDepth.dstAlphaBlendFactor  = VK_BLEND_FACTOR_ONE;
        pipelineAdditiveNoDepth =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfigAdditiveNoDepth);

        VulkanPipelineConfig pConfigAdditiveNoDepthDS = pConfigAdditiveNoDepth;
        pConfigAdditiveNoDepthDS.cullMode             = VK_CULL_MODE_NONE;
        pipelineAdditiveNoDepthDoubleSided =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfigAdditiveNoDepthDS);

        VulkanPipelineConfig pbrConfig = pConfig;
        pbrConfig.fragmentShaderPath   = GraphicsConstants::PBR_F_SHADER_PATH;
        pipelineLit = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pbrConfig);

        VulkanPipelineConfig pbrConfigDS = pbrConfig;
        pbrConfigDS.cullMode             = VK_CULL_MODE_NONE;
        pipelineLitDoubleSided = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pbrConfigDS);

        VulkanPipelineConfig pbrConfigAlphaNoDepth = pbrConfig;
        pbrConfigAlphaNoDepth.depthWriteEnable     = false;
        pipelineLitAlphaNoDepth =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pbrConfigAlphaNoDepth);

        VulkanPipelineConfig pbrConfigAlphaNoDepthDS = pbrConfigAlphaNoDepth;
        pbrConfigAlphaNoDepthDS.cullMode             = VK_CULL_MODE_NONE;
        pipelineLitAlphaNoDepthDoubleSided =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pbrConfigAlphaNoDepthDS);

        VulkanPipelineConfig pbrConfigAdditiveNoDepth = pbrConfigAlphaNoDepth;
        pbrConfigAdditiveNoDepth.srcColorBlendFactor  = VK_BLEND_FACTOR_SRC_ALPHA;
        pbrConfigAdditiveNoDepth.dstColorBlendFactor  = VK_BLEND_FACTOR_ONE;
        pbrConfigAdditiveNoDepth.srcAlphaBlendFactor  = VK_BLEND_FACTOR_ONE;
        pbrConfigAdditiveNoDepth.dstAlphaBlendFactor  = VK_BLEND_FACTOR_ONE;
        pipelineLitAdditiveNoDepth =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pbrConfigAdditiveNoDepth);

        VulkanPipelineConfig pbrConfigAdditiveNoDepthDS = pbrConfigAdditiveNoDepth;
        pbrConfigAdditiveNoDepthDS.cullMode             = VK_CULL_MODE_NONE;
        pipelineLitAdditiveNoDepthDoubleSided =
            std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pbrConfigAdditiveNoDepthDS);

        FramebufferManagerConfig fbConfig;
        fbConfig.colorImageViews     = colorImageViews;
        fbConfig.attachmentImageView = depthImageView;
        fbConfig.vkRenderpass        = renderPass->getRenderPass();
        fbConfig.width               = renderExtent.width;
        fbConfig.height              = renderExtent.height;
        fbConfig.framebufferCount    = framebufferCount;
        framebuffers                 = std::make_unique<FramebufferManager>(backendContext, fbConfig);

        const VkDeviceSize instanceBufSize =
            static_cast<VkDeviceSize>(GraphicsConstants::MAX_RENDERABLE_OBJECTS) * sizeof(uint32_t);
        for (uint32_t f = 0; f < GraphicsConstants::MAX_FRAMES_IN_FLIGHT; ++f)
        {
            BufferUtil::createMappedBuffer(backendContext.device(),
                                           backendContext.physicalDevice(),
                                           instanceBufSize,
                                           VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                           instanceBuffers[f],
                                           instanceBufferMemory[f],
                                           instanceBufferMapped[f]);
        }

        maxRecordingSlots = threadPool.threadCount() + 1u;
        secondaryCommandPools.assign(GraphicsConstants::MAX_FRAMES_IN_FLIGHT,
                                     std::vector<VkCommandPool>(maxRecordingSlots, VK_NULL_HANDLE));
        secondaryCommandBuffers.assign(GraphicsConstants::MAX_FRAMES_IN_FLIGHT,
                                       std::vector<VkCommandBuffer>(maxRecordingSlots, VK_NULL_HANDLE));

        QueueFamilyIndices indices = backendContext.queueFamilyIndices();
        for (uint32_t frameIndex = 0; frameIndex < GraphicsConstants::MAX_FRAMES_IN_FLIGHT; ++frameIndex)
        {
            for (uint32_t slot = 0; slot < maxRecordingSlots; ++slot)
            {
                VkCommandPoolCreateInfo poolInfo{};
                poolInfo.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
                poolInfo.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
                poolInfo.queueFamilyIndex = indices.graphicsFamily.value();

                requireVulkanSuccess(
                    vkCreateCommandPool(
                        backendContext.device(), &poolInfo, nullptr, &secondaryCommandPools[frameIndex][slot]),
                    "failed to create secondary command pool");

                VkCommandBufferAllocateInfo allocInfo{};
                allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
                allocInfo.commandPool        = secondaryCommandPools[frameIndex][slot];
                allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_SECONDARY;
                allocInfo.commandBufferCount = 1;

                requireVulkanSuccess(vkAllocateCommandBuffers(backendContext.device(),
                                                              &allocInfo,
                                                              &secondaryCommandBuffers[frameIndex][slot]),
                                     "failed to allocate secondary command buffer");
            }
        }

        preparedBatches.reserve(GraphicsConstants::MAX_RENDERABLE_OBJECTS);
        chunkRanges.reserve(maxRecordingSlots);
        secondaryExecutionBuffers.resize(maxRecordingSlots, VK_NULL_HANDLE);
        chunkStats.resize(maxRecordingSlots);
    }
    catch (...)
    {
        releaseRecordingResources();
        throw;
    }
}

SceneRenderStage::~SceneRenderStage()
{
    releaseRecordingResources();
}

void SceneRenderStage::declareResources(GtsFrameGraph& graph)
{
    for (const auto shadowHandle : shadowHandles)
        graph.declareRead(*this,
                          shadowHandle,
                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                          VK_ACCESS_SHADER_READ_BIT,
                          VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
    graph.declareWrite(*this,
                       outputHandle,
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                       VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                       colorFinalLayout);

    graph.declareWrite(*this,
                       depthHandle,
                       VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                       VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                       VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
}

VulkanModelFrame SceneRenderStage::prepareModels(const GtsModelFrameData&          modelFrame,
                                                 const std::vector<RenderCommand>& originalCommands,
                                                 const MaterialFrameData&          originalMaterials,
                                                 uint32_t                          currentFrame)
{
    VulkanModelFrame output;
    if (!modelFrame.staticDraws.empty())
    {
        if (!staticModelDraws)
            staticModelDraws = std::make_unique<VulkanModelStaticDraws>(resources);
        output.commands.reserve(originalCommands.size() + modelFrame.staticDraws.size());
        output.commands  = originalCommands;
        output.materials = originalMaterials;
    }
    // Even an empty frame retires placements after its fence.
    if (staticModelDraws)
        staticModelDraws->append(modelFrame, currentFrame, output);
    if (!modelFrame.skinnedDraws.empty() && !skinnedRenderer)
        skinnedRenderer = std::make_unique<VulkanSkinnedSceneRenderer>(
            backendContext, descriptorSetManager, resources, renderPass->getRenderPass());
    if (skinnedRenderer)
    {
        output.skinned = skinnedRenderer.get();
        output.deformingFaces |= skinnedRenderer->prepare(modelFrame, currentFrame);
    }
    return output;
}

void SceneRenderStage::record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame)
{
    const auto&      originalCommands  = dataSource == DataSource::EditorPreview
                                             ? graph.getData<EditorPreviewRenderData>().renderList
                                             : graph.getData<std::vector<RenderCommand>>();
    const auto&      originalMaterials = dataSource == DataSource::EditorPreview
                                             ? graph.getData<EditorPreviewRenderData>().materialFrameData
                                             : graph.getData<MaterialFrameData>();
    VulkanModelFrame preview;
    if (dataSource == DataSource::EditorPreview)
        preview = prepareModels(
            graph.getData<EditorPreviewRenderData>().modelFrame, originalCommands, originalMaterials, currentFrame);
    const auto& models     = dataSource == DataSource::EditorPreview ? preview : graph.getData<VulkanModelFrame>();
    const auto& renderList = models.commands.empty() ? originalCommands : models.commands;
    const auto& materialFrameData = models.commands.empty() ? originalMaterials : models.materials;
    const RenderViewportRect viewport =
        (dataSource == DataSource::EditorPreview ? graph.getData<EditorPreviewRenderData>().viewport
                                                 : graph.getData<RenderViewportFrame>().sceneRenderViewport)
            .clampedTo(static_cast<int>(renderExtent.width), static_cast<int>(renderExtent.height));

    lastTriangleCount      = 0;
    lastDrawCalls          = 0;
    lastPipelineBinds      = 0;
    lastDescriptorBinds    = 0;
    lastPipelineSwitches   = 0;
    lastTextureSwitches    = 0;
    lastPreparedBatchCount = 0;
    lastInstanceSlotCount  = 0;
    lastBatchCacheHit      = false;
    lastBatchCacheMiss     = false;

    prepareBatches(renderList, materialFrameData, currentFrame);

    const auto& views = dataSource == DataSource::EditorPreview ? graph.getData<EditorPreviewRenderData>().cameraUploads
                                                                : graph.getData<std::vector<CameraUploadCommand>>();
    for (const auto& view : views)
    {
        if (view.lighting.pointCount <= CameraUBO::PointCapacity)
            continue;
        const auto* camera = resources.getCameraView(view.cameraViewID);
        if (!camera)
            continue;
        if (!pointLightGrid)
            pointLightGrid =
                std::make_unique<PointLightGrid>(backendContext, descriptorSetManager.getDescriptorSetLayouts()[0]);
        const auto lights = std::span(view.lighting.point).first(view.lighting.pointCount);
        pointLightGrid->record(cmd,
                               camera->descriptorSets[currentFrame],
                               camera->pointBuffers[currentFrame],
                               lights,
                               view.cameraWorldPosition,
                               viewport);
    }

    if (renderList.empty() || renderList[0].cameraViewID == 0)
    {
        recordInline(cmd, imageIndex, currentFrame, renderList, viewport);
        return;
    }

    if ((!skinnedRenderer || !skinnedRenderer->hasDraws(currentFrame)) &&
        (threadPool.threadCount() > 0 && renderList.size() >= PARALLEL_RECORDING_THRESHOLD && firstWater > 1))
    {

        for (uint32_t slot = 0; slot < maxRecordingSlots; ++slot)
        {
            requireVulkanSuccess(
                vkResetCommandPool(backendContext.device(), secondaryCommandPools[currentFrame][slot], 0),
                "failed to reset secondary command pool");
        }

        recordParallel(cmd, imageIndex, currentFrame, renderList, viewport);
    }
    else
    {
        recordInline(cmd, imageIndex, currentFrame, renderList, viewport);
    }

    if (firstWater == waterEnd)
        return;

    if (!waterPass)
        waterPass = std::make_unique<WaterPass>(
            backendContext, descriptorSetManager, renderExtent, sceneFormat, sceneDepthFormat, colorFinalLayout);

    const auto                  globals = resolveGlobalDescriptorSets(currentFrame, renderList.front().cameraViewID);
    std::array<VkClearValue, 2> clear{};
    waterPass->begin(cmd,
                     makeRenderPassBeginInfo(imageIndex, clear),
                     graph.image(outputHandle, imageIndex),
                     graph.image(depthHandle, imageIndex),
                     viewport);
    setViewportAndScissor(cmd, viewport);
    const auto seconds = graph.getData<SceneAnimationTime>().seconds;
    waterPass->bindView(cmd, currentFrame, globals.camera, globals.object, viewport, seconds);
    chunkStats[0]         = {};
    auto& stats           = chunkStats[0];
    stats.descriptorBinds = 2;
    recordBatchRange(cmd, currentFrame, firstWater, waterEnd, stats);
    if (waterEnd < preparedBatches.size())
    {
        bindGlobalDescriptorSets(cmd, globals, stats);
        recordBatchRange(cmd, currentFrame, waterEnd, static_cast<uint32_t>(preparedBatches.size()), stats);
    }
    aggregateChunkStats(1);
    vkCmdEndRenderPass(cmd);
}

uint32_t SceneRenderStage::getLastTriangleCount() const
{
    return lastTriangleCount;
}

uint32_t SceneRenderStage::getLastDrawCalls() const
{
    return lastDrawCalls;
}

uint32_t SceneRenderStage::getLastPipelineSwitches() const
{
    return lastPipelineSwitches;
}

uint32_t SceneRenderStage::getLastPipelineBinds() const
{
    return lastPipelineBinds;
}

uint32_t SceneRenderStage::getLastDescriptorBinds() const
{
    return lastDescriptorBinds;
}

uint32_t SceneRenderStage::getLastTextureSwitches() const
{
    return lastTextureSwitches;
}

uint32_t SceneRenderStage::getLastBatchCacheHit() const
{
    return lastBatchCacheHit ? 1u : 0u;
}

uint32_t SceneRenderStage::getLastBatchCacheMiss() const
{
    return lastBatchCacheMiss ? 1u : 0u;
}

uint32_t SceneRenderStage::getLastPreparedBatchCount() const
{
    return lastPreparedBatchCount;
}

uint32_t SceneRenderStage::getLastInstanceSlotCount() const
{
    return lastInstanceSlotCount;
}

void SceneRenderStage::releaseRecordingResources()
{

    for (uint32_t frameIndex = 0; frameIndex < secondaryCommandPools.size(); ++frameIndex)
    {
        for (uint32_t slot = 0; slot < secondaryCommandPools[frameIndex].size(); ++slot)
        {
            if (secondaryCommandPools[frameIndex][slot] != VK_NULL_HANDLE)
            {
                vkDestroyCommandPool(backendContext.device(), secondaryCommandPools[frameIndex][slot], nullptr);
            }
        }
    }

    for (uint32_t f = 0; f < GraphicsConstants::MAX_FRAMES_IN_FLIGHT; ++f)
    {
        if (instanceBufferMapped[f])
            vkUnmapMemory(backendContext.device(), instanceBufferMemory[f]);
        if (instanceBuffers[f] != VK_NULL_HANDLE)
            vkDestroyBuffer(backendContext.device(), instanceBuffers[f], nullptr);
        if (instanceBufferMemory[f] != VK_NULL_HANDLE)
            vkFreeMemory(backendContext.device(), instanceBufferMemory[f], nullptr);
    }
}
