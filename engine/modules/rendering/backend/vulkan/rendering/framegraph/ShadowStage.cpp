#include <optional>
#include "SceneRenderInputs.h"
#include "ShadowStage.h"
#include "../skinning/VulkanSkinnedSceneRenderer.h"

#include "Attachment.h"
#include "DescriptorSetManager.h"
#include "GraphicsConstants.h"
#include "GtsFrameGraph.h"
#include "MeshResource.h"
#include "RenderResourceManager.h"
#include "ShadowMaps.h"
#include "VulkanFramebufferSet.h"
#include "VulkanFramebufferSetConfig.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"

ShadowStage::ShadowStage(VulkanBackendContext&                                               context,
                         RenderResourceManager&                                              resources,
                         const std::array<GtsResourceHandle, gts::rendering::ShadowMapCount> depth)
    : GtsRenderStage("ShadowStage"), resources(resources), depth(depth)
{
    const auto&            map = resources.getShadowMaps();
    VulkanRenderPassConfig pass;
    pass.depthFormat      = map.format;
    pass.depthStoreOp     = VK_ATTACHMENT_STORE_OP_STORE;
    pass.depthFinalLayout = map.sampledDepth.front().imageLayout;
    renderPass            = std::make_unique<VulkanRenderPass>(context, pass);

    VulkanFramebufferSetConfig target;
    target.renderPass = renderPass->getRenderPass();
    for (size_t slot = 0; slot < targets.size(); ++slot)
    {
        const auto& image                = map.depth[slot];
        target.width                     = image->extent().width;
        target.height                    = image->extent().height;
        target.attachmentsPerFramebuffer = {{image->getImageView()}};
        targets[slot].framebuffers       = std::make_unique<VulkanFramebufferSet>(context, target);
    }

    auto config = VulkanPipelineConfig::shadow(target.renderPass, GraphicsConstants::SHADOW_V_SHADER_PATH);
    config.vertexAttributes.resize(1);
    pipeline = std::make_unique<VulkanPipeline>(context, resources.getDescriptorSetManager(), config);
}

ShadowStage::~ShadowStage() = default;

void ShadowStage::declareResources(GtsFrameGraph& graph)
{
    // The render pass leaves the image readable, including frames that reuse the previous map.
    for (const auto handle : depth)
        graph.declareWrite(*this,
                           handle,
                           VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                           VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                           VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
}

void ShadowStage::record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t, const uint32_t currentFrame)
{
    const auto&  views   = graph.getData<SceneRenderInputs>().cameraUploads;
    const auto&  models  = graph.getData<VulkanModelFrame>();
    const auto&  maps    = resources.getShadowMaps();
    const auto   layout  = pipeline->getPipelineLayout();
    const auto   objects = resources.getObjectSSBODescriptorSet(currentFrame);
    VkClearValue clear{};
    clear.depthStencil.depth = 1.0f;
    VkRenderPassBeginInfo begin{};
    begin.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    begin.renderPass      = renderPass->getRenderPass();
    begin.clearValueCount = 1;
    begin.pClearValues    = &clear;

    for (size_t slot = 0; slot < targets.size(); ++slot)
    {
        auto&       target = targets[slot];
        const auto* view   = views.empty() || views.front().shadowMaps[slot].empty() ? nullptr : &views.front();
        // A disabled map still needs a readable descriptor layout on its first frame.
        // Invalidate its contents without clearing the image on subsequent inactive frames.
        if (!view && target.resolutionDivisor != 0)
        {
            target.cacheValid = false;
            continue;
        }
        const uint32_t divisor = view ? view->lighting.shadowResolutionDivisor : 1;
        // Camera motion, scrolling UVs and intensity changes leave light-space depth unchanged.
        const auto& rigid     = models.rigid[slot];
        const auto  shift     = slot * gts::rendering::ShadowFaceCount;
        const auto  deforming = (models.deformingFaces >> shift) & gts::rendering::ShadowFaceMask;
        if (view && target.cacheValid && target.resolutionDivisor == divisor && !deforming &&
            target.cachedModels == rigid && target.cachedView == view->cameraViewID &&
            target.cachedFaces == view->shadowMaps[slot])
            continue;

        // Even unused descriptors need a readable initial layout.
        target.resolutionDivisor = divisor;
        const auto       image   = maps.depth[slot]->extent();
        const VkExtent2D extent  = view ? VkExtent2D{image.width / divisor, image.height / divisor} : VkExtent2D{1, 1};
        begin.framebuffer        = target.framebuffers->getFramebuffers().front();
        begin.renderArea.extent  = extent;
        vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
        // Once a moving caster leaves, redraw once more to remove its last silhouette.
        target.cacheValid = view && !deforming;
        if (view)
        {
            const auto&    faces = view->shadowMaps[slot];
            const uint32_t size  = slot == 0 ? extent.width : extent.width / 3;

            for (uint32_t i = 0; i < faces.size(); ++i)
            {
                const auto&    face = faces[i];
                const uint32_t bit  = 1u << i;
                if (face.casters.empty() && rigid.empty() && !(deforming & bit))
                    continue;
                const int32_t    x = static_cast<int32_t>((i % 3) * size);
                const int32_t    y = static_cast<int32_t>((i / 3) * size);
                const VkViewport viewport{static_cast<float>(x),
                                          static_cast<float>(y),
                                          static_cast<float>(size),
                                          static_cast<float>(size),
                                          0,
                                          1};
                const VkRect2D   scissor{{x, y}, {size, size}};
                vkCmdSetViewport(cmd, 0, 1, &viewport);
                vkCmdSetScissor(cmd, 0, 1, &scissor);
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &objects, 0, nullptr);
                vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4), &face.viewProjection);
                mesh_id_type bound = 0;
                const auto   draw  = [&](mesh_id_type          id,
                                         ssbo_id_type          objectSlot,
                                         uint32_t              first,
                                         uint32_t              count,
                                         std::optional<size_t> submesh)
                {
                    const auto* mesh = resources.getMesh(id);
                    if (!mesh)
                    {
                        target.cacheValid = false;
                        return;
                    }
                    if (submesh)
                    {
                        const auto& range = mesh->submeshes.at(*submesh);
                        first = range.firstIndex;
                        count = range.indexCount;
                    }
                    if (bound != id)
                    {
                        mesh->bindVertexAndIndexBuffers(cmd);
                        bound = id;
                    }
                    vkCmdDrawIndexed(cmd, count ? count : mesh->metadata.indexCount, 1, first, 0, objectSlot);
                };
                for (const auto& caster : face.casters)
                    draw(caster.meshID, caster.objectSlot, 0, 0, caster.submesh);
                for (const auto& caster : rigid)
                    if (caster.faces & bit)
                        draw(caster.mesh, caster.slot, caster.firstIndex, caster.indexCount, {});
                if (models.skinned && (deforming & bit))
                    models.skinned->recordShadow(
                        cmd, currentFrame, renderPass->getRenderPass(), bit << shift, face.viewProjection);
            }
            if (target.cacheValid)
            {
                target.cachedModels = rigid;
                target.cachedView   = view->cameraViewID;
                target.cachedFaces  = faces;
            }
        }
        vkCmdEndRenderPass(cmd);
    }
}
