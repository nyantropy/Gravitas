#include "SceneRenderStage.h"
#include <bit>
#include "VulkanResult.h"
#include "CameraBufferResource.h"
#include "MeshResource.h"
#include "QueueFamilyIndices.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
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

VkRenderPassBeginInfo SceneRenderStage::makeRenderPassBeginInfo(uint32_t                     imageIndex,
                                                                std::array<VkClearValue, 2>& clearValues) const
{
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass        = renderPass->getRenderPass();
    renderPassInfo.framebuffer       = framebuffers->getFramebuffers()[imageIndex];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = renderExtent;

    clearValues[0].color = dataSource == DataSource::EditorPreview ? VkClearColorValue{{0.010f, 0.014f, 0.020f, 1.0f}}
                                                                   : VkClearColorValue{{0.0f, 0.0f, 0.0f, 1.0f}};
    clearValues[1].depthStencil    = {1.0f, 0};
    renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    renderPassInfo.pClearValues    = clearValues.data();
    return renderPassInfo;
}

void SceneRenderStage::setViewportAndScissor(VkCommandBuffer cmd, const RenderViewportRect& viewportRect) const
{
    VkViewport viewport{};
    viewport.x        = static_cast<float>(viewportRect.x);
    viewport.y        = static_cast<float>(viewportRect.y);
    viewport.width    = static_cast<float>(viewportRect.width);
    viewport.height   = static_cast<float>(viewportRect.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {viewportRect.x, viewportRect.y};
    scissor.extent = {static_cast<uint32_t>(viewportRect.width), static_cast<uint32_t>(viewportRect.height)};
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

VulkanPipeline* SceneRenderStage::selectPipeline(const PreparedBatch& batch) const
{
    const bool lit = batch.material.shaderFamily == MaterialShaderFamily::StandardSurface &&
                     !batch.material.vertexColorOnly && batch.litCompatible;

    if (batch.material.renderState.blendMode == MaterialBlendMode::Additive)
    {
        if (lit)
        {
            return batch.material.renderState.doubleSided ? pipelineLitAdditiveNoDepthDoubleSided.get()
                                                          : pipelineLitAdditiveNoDepth.get();
        }

        return batch.material.renderState.doubleSided ? pipelineAdditiveNoDepthDoubleSided.get()
                                                      : pipelineAdditiveNoDepth.get();
    }

    if (!batch.material.renderState.depthWrite)
    {
        if (lit)
        {
            return batch.material.renderState.doubleSided ? pipelineLitAlphaNoDepthDoubleSided.get()
                                                          : pipelineLitAlphaNoDepth.get();
        }

        return batch.material.renderState.doubleSided ? pipelineAlphaNoDepthDoubleSided.get()
                                                      : pipelineAlphaNoDepth.get();
    }

    if (lit)
    {
        return batch.material.renderState.doubleSided ? pipelineLitDoubleSided.get() : pipelineLit.get();
    }

    return batch.material.renderState.doubleSided ? pipelineDoubleSided.get() : pipeline.get();
}

SceneRenderStage::GlobalDescriptorSets SceneRenderStage::resolveGlobalDescriptorSets(uint32_t     currentFrame,
                                                                                     view_id_type cameraViewID) const
{
    const CameraBufferResource*         cameraView = resources.getCameraView(cameraViewID);
    const std::vector<VkDescriptorSet>* environmentSets =
        resources.getEnvironmentTextureDescriptorSets(cameraView->environment);
    return {cameraView->descriptorSets[currentFrame],
            resources.getObjectSSBODescriptorSet(currentFrame),
            environmentSets != nullptr ? (*environmentSets)[currentFrame] : VK_NULL_HANDLE};
}

void SceneRenderStage::bindGlobalDescriptorSets(VkCommandBuffer             cmd,
                                                const GlobalDescriptorSets& globalSets,
                                                ChunkStats&                 stats) const
{
    VkDescriptorSet sets[2] = {globalSets.camera, globalSets.object};
    vkCmdBindDescriptorSets(
        cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipelineLayout(), 0, 2, sets, 0, nullptr);
    stats.descriptorBinds += 1;

    if (globalSets.environment != VK_NULL_HANDLE)
    {
        vkCmdBindDescriptorSets(cmd,
                                VK_PIPELINE_BIND_POINT_GRAPHICS,
                                pipeline->getPipelineLayout(),
                                3,
                                1,
                                &globalSets.environment,
                                0,
                                nullptr);
        stats.descriptorBinds += 1;
    }
}

void SceneRenderStage::recordBatchRange(
    VkCommandBuffer cmd, uint32_t currentFrame, uint32_t batchStart, uint32_t batchEnd, ChunkStats& stats) const
{
    const VkDeviceSize zeroOffset    = 0;
    VulkanPipeline*    boundPipeline = nullptr;
    mesh_id_type       boundMesh     = static_cast<mesh_id_type>(-1);
    MaterialTextureIds boundTextures{};
    bool               hasBoundTextureSet = false;
    ScenePushConstants boundPushConstants{};
    bool               hasBoundPushConstants = false;

    for (uint32_t batchIndex = batchStart; batchIndex < batchEnd; ++batchIndex)
    {
        const PreparedBatch& batch = preparedBatches[batchIndex];
        const MeshResource*  mesh  = batch.mesh;
        if (mesh == nullptr || batch.materialTextureSets == nullptr)
            continue;

        VulkanPipeline* activePipeline = selectPipeline(batch);

        if (activePipeline != boundPipeline)
        {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline->getPipeline());
            boundPipeline = activePipeline;
            stats.pipelineBinds += 1;
            stats.pipelineSwitches += 1;
        }

        if (batch.meshID != boundMesh)
        {
            vkCmdBindVertexBuffers(cmd, 0, 1, &mesh->vertexBuffer, &zeroOffset);
            vkCmdBindIndexBuffer(cmd, mesh->indexBuffer, 0, VK_INDEX_TYPE_UINT32);
            boundMesh = batch.meshID;
        }

        if (!hasBoundTextureSet || batch.material.textures != boundTextures)
        {
            const VkDescriptorSet materialTextureSet = (*batch.materialTextureSets)[currentFrame];
            vkCmdBindDescriptorSets(cmd,
                                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    activePipeline->getPipelineLayout(),
                                    2,
                                    1,
                                    &materialTextureSet,
                                    0,
                                    nullptr);
            boundTextures      = batch.material.textures;
            hasBoundTextureSet = true;
            stats.descriptorBinds += 1;
            stats.textureSwitches += 1;
        }

        ScenePushConstants pushConstants;
        pushConstants.materialFlags = {
            batch.material.vertexColorOnly ? 1 : 0, static_cast<int32_t>(batch.effectiveFeatureFlags), 0, 0};
        pushConstants.baseColor              = batch.material.parameters.baseColor;
        pushConstants.surfaceFactors         = batch.material.parameters.surfaceParameters;
        pushConstants.emissiveFactorStrength = batch.material.parameters.emissiveFactorStrength;

        if (!hasBoundPushConstants ||
            !(pushConstants.materialFlags.x == boundPushConstants.materialFlags.x &&
              pushConstants.materialFlags.y == boundPushConstants.materialFlags.y &&
              pushConstants.materialFlags.z == boundPushConstants.materialFlags.z &&
              pushConstants.materialFlags.w == boundPushConstants.materialFlags.w &&
              pushConstants.baseColor == boundPushConstants.baseColor &&
              pushConstants.surfaceFactors == boundPushConstants.surfaceFactors &&
              pushConstants.emissiveFactorStrength == boundPushConstants.emissiveFactorStrength))
        {
            vkCmdPushConstants(cmd,
                               activePipeline->getPipelineLayout(),
                               VK_SHADER_STAGE_FRAGMENT_BIT,
                               0,
                               sizeof(ScenePushConstants),
                               &pushConstants);
            boundPushConstants    = pushConstants;
            hasBoundPushConstants = true;
        }

        VkDeviceSize instanceOffset = static_cast<VkDeviceSize>(batch.instanceOffset) * sizeof(uint32_t);
        vkCmdBindVertexBuffers(cmd, 1, 1, &instanceBuffers[currentFrame], &instanceOffset);

        vkCmdDrawIndexed(cmd, batch.indexCount, batch.instanceCount, batch.firstIndex, 0, 0);

        stats.triangles += (batch.indexCount / 3) * batch.instanceCount;
        stats.drawCalls += 1;
    }
}

void SceneRenderStage::aggregateChunkStats(uint32_t chunkCount)
{
    for (uint32_t i = 0; i < chunkCount; ++i)
    {
        lastTriangleCount += chunkStats[i].triangles;
        lastDrawCalls += chunkStats[i].drawCalls;
        lastPipelineBinds += chunkStats[i].pipelineBinds;
        lastDescriptorBinds += chunkStats[i].descriptorBinds;
        lastPipelineSwitches += chunkStats[i].pipelineSwitches;
        lastTextureSwitches += chunkStats[i].textureSwitches;
    }
}

uint32_t SceneRenderStage::buildChunkRanges(const std::vector<RenderCommand>& renderList)
{
    chunkRanges.clear();

    const uint32_t batchCount = static_cast<uint32_t>(preparedBatches.size());
    if (batchCount == 0)
        return 0;

    const uint32_t desiredChunks     = std::min(maxRecordingSlots, batchCount);
    uint32_t       nextBatch         = 0;
    uint32_t       remainingCommands = 0;
    for (const PreparedBatch& batch : preparedBatches)
        remainingCommands += batch.instanceCount;
    uint32_t remainingChunks = desiredChunks;

    while (nextBatch < batchCount && remainingChunks > 0)
    {
        const uint32_t targetCommands      = (remainingCommands + remainingChunks - 1) / remainingChunks;
        uint32_t       accumulatedCommands = 0;
        const uint32_t startBatch          = nextBatch;

        while (nextBatch < batchCount)
        {
            const uint32_t batchCommands        = preparedBatches[nextBatch].instanceCount;
            const uint32_t batchesLeftAfterThis = batchCount - (nextBatch + 1);
            const uint32_t chunksLeftAfterThis  = remainingChunks - 1;

            if (accumulatedCommands > 0 && accumulatedCommands + batchCommands > targetCommands &&
                batchesLeftAfterThis >= chunksLeftAfterThis)
            {
                break;
            }

            accumulatedCommands += batchCommands;
            nextBatch += 1;

            if (batchesLeftAfterThis < chunksLeftAfterThis)
                break;
        }

        chunkRanges.push_back({startBatch, nextBatch});
        remainingCommands -= accumulatedCommands;
        remainingChunks -= 1;
    }

    return static_cast<uint32_t>(chunkRanges.size());
}

void SceneRenderStage::beginSecondaryCommandBuffer(VkCommandBuffer cmd, uint32_t imageIndex) const
{
    VkCommandBufferInheritanceInfo inheritance{};
    inheritance.sType       = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO;
    inheritance.renderPass  = renderPass->getRenderPass();
    inheritance.subpass     = 0;
    inheritance.framebuffer = framebuffers->getFramebuffers()[imageIndex];

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT | VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT;
    beginInfo.pInheritanceInfo = &inheritance;

    requireVulkanSuccess(vkBeginCommandBuffer(cmd, &beginInfo), "failed to begin secondary command buffer");
}

void SceneRenderStage::recordInline(VkCommandBuffer                   cmd,
                                    uint32_t                          imageIndex,
                                    uint32_t                          currentFrame,
                                    const std::vector<RenderCommand>& renderList,
                                    const RenderViewportRect&         viewport)
{
    std::array<VkClearValue, 2> clearValues{};
    VkRenderPassBeginInfo       renderPassInfo = makeRenderPassBeginInfo(imageIndex, clearValues);
    vkCmdBeginRenderPass(cmd, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    setViewportAndScissor(cmd, viewport);

    // Opaque skinned draws precede the existing static queues, including transparency.
    if (skinnedRenderer)
        skinnedRenderer->record(cmd, currentFrame);
    if (!preparedBatches.empty() && !renderList.empty() && renderList[0].cameraViewID != 0)
    {
        const GlobalDescriptorSets globalSets = resolveGlobalDescriptorSets(currentFrame, renderList[0].cameraViewID);
        ChunkStats                 inlineStats{};
        bindGlobalDescriptorSets(cmd, globalSets, inlineStats);
        recordBatchRange(cmd, currentFrame, 0, static_cast<uint32_t>(preparedBatches.size()), inlineStats);
        chunkStats[0] = inlineStats;
        aggregateChunkStats(1);
    }
    if (skinnedRenderer)
    {
        lastDrawCalls += skinnedRenderer->getDrawCalls();
        lastTriangleCount += skinnedRenderer->getTriangleCount();
    }
    vkCmdEndRenderPass(cmd);
}

void SceneRenderStage::recordParallel(VkCommandBuffer                   cmd,
                                      uint32_t                          imageIndex,
                                      uint32_t                          currentFrame,
                                      const std::vector<RenderCommand>& renderList,
                                      const RenderViewportRect&         viewport)
{
    const uint32_t chunkCount = buildChunkRanges(renderList);
    if (chunkCount == 0)
    {
        recordInline(cmd, imageIndex, currentFrame, renderList, viewport);
        return;
    }

    const view_id_type         cameraViewID = renderList[0].cameraViewID;
    const GlobalDescriptorSets globalSets   = resolveGlobalDescriptorSets(currentFrame, cameraViewID);

    for (uint32_t i = 0; i < chunkCount; ++i)
        chunkStats[i] = {};

    const uint32_t mainThreadSlot = maxRecordingSlots - 1;

    threadPool.parallelFor(chunkCount,
                           [&](uint32_t chunkIndex)
                           {
                               const uint32_t  slot      = (chunkIndex + 1 == chunkCount) ? mainThreadSlot : chunkIndex;
                               VkCommandBuffer secondary = secondaryCommandBuffers[currentFrame][slot];
                               secondaryExecutionBuffers[chunkIndex] = secondary;

                               beginSecondaryCommandBuffer(secondary, imageIndex);
                               setViewportAndScissor(secondary, viewport);
                               bindGlobalDescriptorSets(secondary, globalSets, chunkStats[chunkIndex]);
                               recordBatchRange(secondary,
                                                currentFrame,
                                                chunkRanges[chunkIndex].start,
                                                chunkRanges[chunkIndex].end,
                                                chunkStats[chunkIndex]);

                               requireVulkanSuccess(vkEndCommandBuffer(secondary),
                                                    "failed to end secondary command buffer");
                           });

    std::array<VkClearValue, 2> clearValues{};
    VkRenderPassBeginInfo       renderPassInfo = makeRenderPassBeginInfo(imageIndex, clearValues);
    vkCmdBeginRenderPass(cmd, &renderPassInfo, VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS);
    vkCmdExecuteCommands(cmd, chunkCount, secondaryExecutionBuffers.data());
    vkCmdEndRenderPass(cmd);

    aggregateChunkStats(chunkCount);
}
