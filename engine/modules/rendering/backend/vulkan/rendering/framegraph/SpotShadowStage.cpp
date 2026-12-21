#include "SpotShadowStage.h"

#include "Attachment.h"
#include "DescriptorSetManager.h"
#include "GraphicsConstants.h"
#include "GtsFrameGraph.h"
#include "MeshResource.h"
#include "RenderResourceManager.h"
#include "SpotShadowMap.h"
#include "VulkanFramebufferSet.h"
#include "VulkanFramebufferSetConfig.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"

SpotShadowStage::SpotShadowStage(VulkanBackendContext&   context,
                                 RenderResourceManager&  resources,
                                 const GtsResourceHandle depth)
    : GtsRenderStage("SpotShadowStage"), resources(resources), depth(depth)
{
    const auto&            map = resources.getSpotShadowMap();
    VulkanRenderPassConfig pass;
    pass.depthFormat      = map.format;
    pass.depthStoreOp     = VK_ATTACHMENT_STORE_OP_STORE;
    pass.depthFinalLayout = map.sampledDepth.imageLayout;
    renderPass            = std::make_unique<VulkanRenderPass>(context, pass);

    VulkanFramebufferSetConfig target;
    target.renderPass                = renderPass->getRenderPass();
    target.width                     = map.depth->extent().width;
    target.height                    = map.depth->extent().height;
    target.attachmentsPerFramebuffer = {{map.depth->getImageView()}};
    framebuffers                     = std::make_unique<VulkanFramebufferSet>(context, target);

    VulkanPipelineConfig config;
    config.vkRenderPass     = target.renderPass;
    config.vertexShaderPath = GraphicsConstants::SHADOW_V_SHADER_PATH;
    config.vertexAttributes.resize(1);
    // Thin walls and stair treads must block the light from either side.
    config.cullMode           = VK_CULL_MODE_NONE;
    config.depthBiasSlope     = 1.65f;
    config.depthBiasConstant  = 2.0f;
    config.pushConstantSize   = sizeof(glm::mat4);
    config.pushConstantStages = VK_SHADER_STAGE_VERTEX_BIT;
    pipeline                  = std::make_unique<VulkanPipeline>(context, resources.getDescriptorSetManager(), config);
}

SpotShadowStage::~SpotShadowStage() = default;

void SpotShadowStage::declareResources(GtsFrameGraph& graph)
{
    // The render pass leaves the image readable, including frames that reuse the previous map.
    graph.declareWrite(*this,
                       depth,
                       VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                       VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                       VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
}

void SpotShadowStage::record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t, const uint32_t currentFrame)
{
    const auto& views = graph.getData<std::vector<CameraUploadCommand>>();
    const auto* view  = views.empty() || views.front().lighting.shadowSpot < 0 ? nullptr : &views.front();
    // Camera motion, scrolling UVs and intensity changes leave light-space depth unchanged.
    if (cacheValid &&
        (!view || (cachedView == view->cameraViewID && cachedProjection == view->lighting.shadowViewProjection &&
                   cachedCasters == view->shadowCasters)))
        return;

    const auto   extent = resources.getSpotShadowMap().depth->extent();
    VkClearValue clear{};
    clear.depthStencil.depth = 1.0f;
    VkRenderPassBeginInfo begin{};
    begin.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    begin.renderPass        = renderPass->getRenderPass();
    begin.framebuffer       = framebuffers->getFramebuffers().front();
    begin.renderArea.extent = extent;
    begin.clearValueCount   = 1;
    begin.pClearValues      = &clear;
    vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
    cacheValid = true;
    if (view)
    {
        const VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
        vkCmdSetViewport(cmd, 0, 1, &viewport);
        vkCmdSetScissor(cmd, 0, 1, &begin.renderArea);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
        const auto layout  = pipeline->getPipelineLayout();
        const auto objects = resources.getObjectSSBODescriptorSet(currentFrame);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &objects, 0, nullptr);
        vkCmdPushConstants(
            cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4), &view->lighting.shadowViewProjection);
        mesh_id_type bound = 0;
        for (const auto& caster : view->shadowCasters)
        {
            const auto* mesh = resources.getMesh(caster.meshID);
            if (!mesh)
            {
                cacheValid = false;
                continue;
            }
            if (bound != caster.meshID)
            {
                mesh->bindVertexAndIndexBuffers(cmd);
                bound = caster.meshID;
            }
            vkCmdDrawIndexed(cmd, mesh->metadata.indexCount, 1, 0, 0, caster.objectSlot);
        }
        cachedView       = view->cameraViewID;
        cachedProjection = view->lighting.shadowViewProjection;
        cachedCasters    = view->shadowCasters;
    }
    vkCmdEndRenderPass(cmd);
}
