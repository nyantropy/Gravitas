#include "ParticleRenderStage.h"
#include "VulkanPipeline.h"
#include "VulkanRenderPass.h"
#include "FramebufferManager.h"
#include "CameraBufferResource.h"
#include "ParticleFrameData.h"
#include "EditorPreviewRenderData.h"
#include "RenderResourceManager.h"
#include "RenderViewport.h"
#include "MeshResource.h"
#include "TextureResource.h"
#include <span>

void ParticleRenderStage::record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame)
{
    const ParticleFrameData& frameData = dataSource == DataSource::EditorPreview
                                             ? graph.getData<EditorPreviewRenderData>().particleData
                                             : graph.getData<ParticleFrameData>();
    const RenderViewportRect viewportRect =
        (dataSource == DataSource::EditorPreview ? graph.getData<EditorPreviewRenderData>().viewport
                                                 : graph.getData<RenderViewportFrame>().sceneRenderViewport)
            .clampedTo(static_cast<int>(renderExtent.width), static_cast<int>(renderExtent.height));
    lastParticleCount = static_cast<uint32_t>(frameData.instances.size() + frameData.meshInstances.size());
    lastDrawCalls     = 0;

    if (frameData.empty() || frameData.cameraViewID == 0)
        return;

    const CameraBufferResource* cameraView = resources.getCameraView(frameData.cameraViewID);
    if (cameraView == nullptr)
        return;

    uploadScratch.clear();
    uploadScratch.reserve(frameData.instances.size());

    for (const ParticleInstance& instance : frameData.instances)
    {
        uploadScratch.push_back(
            {{instance.worldPosition, instance.size.x},
             instance.color,
             instance.uvRect,
             {instance.rotation, instance.size.y, instance.softness, static_cast<float>(instance.spriteShape)},
             {instance.spriteEdgeSoftness, 0.0f, 0.0f, 0.0f}});
    }

    meshUploadScratch.clear();
    meshUploadScratch.reserve(frameData.meshInstances.size());
    for (const ParticleMeshInstance& instance : frameData.meshInstances)
    {
        meshUploadScratch.push_back({instance.modelMatrix, instance.color, instance.uvTransform});
    }

    const VkBuffer instanceVkBuffer = instanceBuffer.upload(currentFrame, std::as_bytes(std::span(uploadScratch)));
    const VkBuffer meshInstanceVkBuffer =
        meshInstanceBuffer.upload(currentFrame, std::as_bytes(std::span(meshUploadScratch)));

    VkRenderPassBeginInfo rpInfo{};
    rpInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpInfo.renderPass        = renderPass->getRenderPass();
    rpInfo.framebuffer       = framebuffers->getFramebuffers()[imageIndex];
    rpInfo.renderArea.offset = {viewportRect.x, viewportRect.y};
    rpInfo.renderArea.extent = {static_cast<uint32_t>(viewportRect.width), static_cast<uint32_t>(viewportRect.height)};
    rpInfo.clearValueCount   = 0;
    rpInfo.pClearValues      = nullptr;
    vkCmdBeginRenderPass(cmd, &rpInfo, VK_SUBPASS_CONTENTS_INLINE);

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

    if (instanceVkBuffer != VK_NULL_HANDLE && !frameData.drawCommands.empty())
    {
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &instanceVkBuffer, &offset);

        const VulkanPipeline* boundPipeline = nullptr;
        texture_id_type       boundTexture  = 0;

        for (const ParticleDrawCommand& draw : frameData.drawCommands)
        {
            const TextureResource* texture = resources.getTexture(draw.textureID);
            if (texture == nullptr)
                continue;

            const VulkanPipeline* pipeline =
                draw.blendMode == ParticleBlendMode::Additive ? pipelineAdditive.get() : pipelineAlpha.get();

            if (pipeline != boundPipeline)
            {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
                vkCmdBindDescriptorSets(cmd,
                                        VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        pipeline->getPipelineLayout(),
                                        0,
                                        1,
                                        &cameraView->descriptorSets[currentFrame],
                                        0,
                                        nullptr);
                vkCmdBindDescriptorSets(cmd,
                                        VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        pipeline->getPipelineLayout(),
                                        2,
                                        1,
                                        &depthDescriptorSets[currentFrame],
                                        0,
                                        nullptr);
                boundPipeline = pipeline;
                boundTexture  = 0;
            }

            if (draw.textureID != boundTexture)
            {
                vkCmdBindDescriptorSets(cmd,
                                        VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        pipeline->getPipelineLayout(),
                                        1,
                                        1,
                                        &texture->descriptorSets[currentFrame],
                                        0,
                                        nullptr);
                boundTexture = draw.textureID;
            }

            vkCmdDraw(cmd, 6, draw.instanceCount, 0, draw.instanceOffset);
            lastDrawCalls += 1;
        }
    }

    if (meshInstanceVkBuffer != VK_NULL_HANDLE && !frameData.meshDrawCommands.empty())
    {
        VulkanPipeline*    boundPipeline = nullptr;
        mesh_id_type       boundMesh     = 0;
        texture_id_type    boundTexture  = 0;

        for (const ParticleMeshDrawCommand& draw : frameData.meshDrawCommands)
        {
            const MeshResource*    mesh    = resources.getMesh(draw.meshID);
            const TextureResource* texture = resources.getTexture(draw.textureID);
            if (mesh == nullptr || texture == nullptr)
                continue;

            VulkanPipeline* pipeline =
                draw.blendMode == ParticleBlendMode::Additive ? pipelineMeshAdditive.get() : pipelineMeshAlpha.get();

            if (pipeline != boundPipeline)
            {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
                vkCmdBindDescriptorSets(cmd,
                                        VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        pipeline->getPipelineLayout(),
                                        0,
                                        1,
                                        &cameraView->descriptorSets[currentFrame],
                                        0,
                                        nullptr);
                boundPipeline = pipeline;
                boundMesh     = 0;
                boundTexture  = 0;
            }

            if (draw.meshID != boundMesh)
            {
                VkBuffer     vertexBuffers[2] = {mesh->vertexRange.buffer, meshInstanceVkBuffer};
                VkDeviceSize offsets[2]       = {mesh->vertexRange.offset,
                                                 static_cast<VkDeviceSize>(draw.instanceOffset) *
                                                     sizeof(ParticleMeshGpuInstance)};
                vkCmdBindVertexBuffers(cmd, 0, 2, vertexBuffers, offsets);
                vkCmdBindIndexBuffer(cmd, mesh->indexRange.buffer, mesh->indexRange.offset, VK_INDEX_TYPE_UINT32);
                boundMesh = draw.meshID;
            }
            else
            {
                const VkDeviceSize instanceOffset =
                    static_cast<VkDeviceSize>(draw.instanceOffset) * sizeof(ParticleMeshGpuInstance);
                vkCmdBindVertexBuffers(cmd, 1, 1, &meshInstanceVkBuffer, &instanceOffset);
            }

            if (draw.textureID != boundTexture)
            {
                vkCmdBindDescriptorSets(cmd,
                                        VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        pipeline->getPipelineLayout(),
                                        1,
                                        1,
                                        &texture->descriptorSets[currentFrame],
                                        0,
                                        nullptr);
                boundTexture = draw.textureID;
            }

            const uint32_t indexCount = static_cast<uint32_t>(mesh->indices.size());
            vkCmdDrawIndexed(cmd, indexCount, draw.instanceCount, 0, 0, 0);
            lastDrawCalls += 1;
        }
    }

    vkCmdEndRenderPass(cmd);
}
