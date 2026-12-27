#include "UiRenderStage.h"
#include <memory>
#include <vector>
#include <span>
#include <stdexcept>
#include <vulkan/vulkan.h>
#include "GlmConfig.h"
#include "GtsFrameGraph.h"
#include "GtsRenderStage.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderPassConfig.h"
#include "VulkanPipeline.h"
#include "VulkanPipelineConfig.h"
#include "FramebufferManager.h"
#include "FramebufferManagerConfig.h"
#include "RenderResourceManager.h"
#include "TextureResource.h"
#include "GraphicsConstants.h"
#include "UiVertexDescription.h"
#include "DescriptorSetManager.h"
#include "VulkanBackendContext.h"
#include "VulkanDynamicBuffer.h"
#include <UiCommand.h>
#include "GtsDebugOverlay.h"
#include "GtsFrameStats.h"

UiRenderStage::UiRenderStage(RenderResourceManager& resources,
                             VulkanBackendContext&  backendContext,
                             DescriptorSetManager&  descriptorSetManager,
                             GtsResourceHandle      outputHandle,
                             GtsFrameStats&         frameStats,
                             bool                   debugEnabledByDefault,
                             VkImageLayout          colorInitialLayout,
                             VkImageLayout          colorFinalLayout,
                             GtsResourceHandle      previewSampleHandle)
    : GtsRenderStage("UiRenderStage"), resources(resources), backendContext(backendContext),
      descriptorSetManager(descriptorSetManager), outputHandle(outputHandle), frameStats(frameStats),
      colorInitialLayout(colorInitialLayout), colorFinalLayout(colorFinalLayout),
      previewSampleHandle(previewSampleHandle),
      vertexBuffer(backendContext, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, INITIAL_VERTEX_CAP * sizeof(UiVertex)),
      indexBuffer(backendContext, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, INITIAL_INDEX_CAP * sizeof(uint32_t))
{
    // Render pass — LOAD_OP_LOAD, no depth, composites onto the text layer.
    VulkanRenderPassConfig rpConfig;
    rpConfig.colorFormat        = backendContext.frameOutputFormat();
    rpConfig.colorLoadOp        = VK_ATTACHMENT_LOAD_OP_LOAD;
    rpConfig.colorInitialLayout = colorInitialLayout;
    rpConfig.colorFinalLayout   = colorFinalLayout;
    rpConfig.hasDepthAttachment = false;
    renderPass                  = std::make_unique<VulkanRenderPass>(backendContext, rpConfig);

    // Pipeline — alpha blend, no depth, UI vertex layout, push constant mat4 + float.
    VulkanPipelineConfig pConfig;
    pConfig.vertexShaderPath   = GraphicsConstants::UI_V_SHADER_PATH;
    pConfig.fragmentShaderPath = GraphicsConstants::UI_F_SHADER_PATH;
    pConfig.vkRenderPass       = renderPass->getRenderPass();
    {
        auto b                   = UiVertexDescription::getBindingDescription();
        auto a                   = UiVertexDescription::getAttributeDescriptions();
        pConfig.vertexBindings   = {b};
        pConfig.vertexAttributes = std::vector<VkVertexInputAttributeDescription>(a.begin(), a.end());
    }
    pConfig.depthTestEnable      = false;
    pConfig.depthWriteEnable     = false;
    pConfig.cullMode             = VK_CULL_MODE_NONE;
    pConfig.blendEnable          = true;
    pConfig.srcColorBlendFactor  = VK_BLEND_FACTOR_SRC_ALPHA;
    pConfig.dstColorBlendFactor  = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    pConfig.colorBlendOp         = VK_BLEND_OP_ADD;
    pConfig.srcAlphaBlendFactor  = VK_BLEND_FACTOR_ONE;
    pConfig.dstAlphaBlendFactor  = VK_BLEND_FACTOR_ZERO;
    pConfig.alphaBlendOp         = VK_BLEND_OP_ADD;
    pConfig.pushConstantSize     = sizeof(UiPushConstants);
    pConfig.pushConstantStages   = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pConfig.descriptorSetLayouts = {descriptorSetManager.getDescriptorSetLayouts()[2]};
    pipeline                     = std::make_unique<VulkanPipeline>(backendContext, descriptorSetManager, pConfig);

    // Framebuffers — frame output image views only, no depth.
    FramebufferManagerConfig fbConfig;
    fbConfig.vkRenderpass       = renderPass->getRenderPass();
    fbConfig.hasDepthAttachment = false;
    // attachmentImageView intentionally not set — no depth
    framebuffers = std::make_unique<FramebufferManager>(backendContext, fbConfig);

    // Load a fallback texture for ColoredQuad commands (shader ignores it
    // when useTexture == 0.0, but Vulkan requires a valid descriptor set).
    fallbackTextureID =
        resources.requestTexture(GraphicsConstants::ENGINE_RESOURCES + "/textures/engine_ui_fallback.png");

    debugOverlay = std::make_unique<GtsDebugOverlay>(resources);
    debugOverlay->setEnabled(debugEnabledByDefault);
}

GtsDebugOverlay& UiRenderStage::getDebugOverlay()
{
    return *debugOverlay;
}

void UiRenderStage::declareResources(GtsFrameGraph& graph)
{
    if (previewSampleHandle != GTS_INVALID_RESOURCE)
    {
        graph.declareRead(*this,
                          previewSampleHandle,
                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                          VK_ACCESS_SHADER_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    // Write-after-write serialization orders UiRenderStage after
    // SceneRenderStage — no explicit read declaration needed here.
    // Include the attachment load in the ordered writer's access mask.
    graph.declareWrite(*this,
                       outputHandle,
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                       VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                       colorFinalLayout);
}

void UiRenderStage::record(VkCommandBuffer cmd, GtsFrameGraph& graph, uint32_t imageIndex, uint32_t currentFrame)
{
    const UiCommandBuffer& baseUiBuffer = graph.getData<UiCommandBuffer>();

    {
        frameStats.uiVertexCount                = static_cast<uint32_t>(baseUiBuffer.vertices.size());
        frameStats.uiIndexCount                 = static_cast<uint32_t>(baseUiBuffer.indices.size());
        frameStats.uiRenderDrawCalls            = static_cast<uint32_t>(baseUiBuffer.commands.size());
        frameStats.uiSubmittedDrawCalls         = 0;
        frameStats.uiSubmittedColoredDrawCalls  = 0;
        frameStats.uiSubmittedTexturedDrawCalls = 0;
        frameStats.uiSkippedDrawCalls           = 0;
        frameStats.uiUploadBytes = static_cast<uint32_t>(baseUiBuffer.vertices.size() * sizeof(UiVertex) +
                                                         baseUiBuffer.indices.size() * sizeof(uint32_t));
    }

    // Always update rolling stats so averages are warm when overlay is toggled on.

    debugOverlay->update(frameStats);

    const UiCommandBuffer* uiBuffer = &baseUiBuffer;
    if (debugOverlay->isEnabled())
    {
        overlayScratch = baseUiBuffer;
        debugOverlay->appendToBuffer(overlayScratch, frameStats, backendContext.frameOutputExtent());
        uiBuffer = &overlayScratch;
    }

    if (uiBuffer->empty())
        return;

    // Upload vertices and indices.
    const VkBuffer vb = vertexBuffer.upload(currentFrame, std::as_bytes(std::span(uiBuffer->vertices)));
    const VkBuffer ib = indexBuffer.upload(currentFrame, std::as_bytes(std::span(uiBuffer->indices)));
    if (vb == VK_NULL_HANDLE || ib == VK_NULL_HANDLE)
        throw std::runtime_error("UI draw commands require vertex and index data");

    // Begin render pass.
    VkRenderPassBeginInfo rpInfo{};
    rpInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpInfo.renderPass        = renderPass->getRenderPass();
    rpInfo.framebuffer       = framebuffers->getFramebuffers()[imageIndex];
    rpInfo.renderArea.offset = {0, 0};
    rpInfo.renderArea.extent = backendContext.frameOutputExtent();
    rpInfo.clearValueCount   = 0;
    rpInfo.pClearValues      = nullptr;
    vkCmdBeginRenderPass(cmd, &rpInfo, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport vp{};
    vp.x        = 0.0f;
    vp.y        = 0.0f;
    vp.width    = static_cast<float>(backendContext.frameOutputExtent().width);
    vp.height   = static_cast<float>(backendContext.frameOutputExtent().height);
    vp.minDepth = 0.0f;
    vp.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &vp);

    const auto         extent = backendContext.frameOutputExtent();
    const auto         output = RenderViewportRect::full(extent.width, extent.height);
    RenderViewportRect activeClip{0, 0, 0, 0};

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());

    // DONT EVER CHANGE THIS, WE HAVE TO FLIP TOP AND BOT BECAUSE OF GLM SETTINGS, SO DONT CHANGE THIS
    UiPushConstants pushConstants;
    pushConstants.proj = glm::ortho(0.0f, 1.0f, 0.0f, 1.0f, -1.0f, 1.0f);

    const VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(cmd, 0, 1, &vb, offsets);
    vkCmdBindIndexBuffer(cmd, ib, 0, VK_INDEX_TYPE_UINT32);

    texture_id_type boundTextureID  = 0;
    float           boundUseTexture = -1.0f;
    // One draw call per UiDrawCommand. Adjacent commands are merged earlier
    // by UiCommandBuffer, so this loop avoids redundant state updates.
    for (const auto& drawCmd : uiBuffer->commands)
    {
        const auto& clip = drawCmd.clip.valid() ? drawCmd.clip : output;
        if (clip != activeClip)
        {
            activeClip            = clip;
            const auto     bounds = clip.clampedTo(output.width, output.height);
            const VkRect2D scissor{{bounds.x, bounds.y},
                                   {static_cast<uint32_t>(bounds.width), static_cast<uint32_t>(bounds.height)}};
            vkCmdSetScissor(cmd, 0, 1, &scissor);
        }

        // Resolve texture — fall back for ColoredQuad (useTexture=0 in shader).
        texture_id_type resolvedID = (drawCmd.type == UiDrawType::TexturedQuad) ? drawCmd.textureID : fallbackTextureID;

        const TextureResource* tex = resources.getTexture(resolvedID);
        if (!tex)
            tex = resources.getTexture(fallbackTextureID);
        if (!tex)
        {

            ++frameStats.uiSkippedDrawCalls;
            continue;
        }

        if (resolvedID != boundTextureID)
        {
            vkCmdBindDescriptorSets(cmd,
                                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    pipeline->getPipelineLayout(),
                                    0,
                                    1,
                                    &tex->descriptorSets[currentFrame],
                                    0,
                                    nullptr);
            boundTextureID = resolvedID;
        }

        pushConstants.useTexture = (drawCmd.type == UiDrawType::TexturedQuad) ? 1.0f : 0.0f;
        if (pushConstants.useTexture != boundUseTexture)
        {
            vkCmdPushConstants(cmd,
                               pipeline->getPipelineLayout(),
                               VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                               0,
                               sizeof(UiPushConstants),
                               &pushConstants);
            boundUseTexture = pushConstants.useTexture;
        }

        vkCmdDrawIndexed(cmd, drawCmd.indexCount, 1, drawCmd.indexOffset, 0, 0);

        {
            ++frameStats.uiSubmittedDrawCalls;
            if (drawCmd.type == UiDrawType::TexturedQuad)
                ++frameStats.uiSubmittedTexturedDrawCalls;
            else
                ++frameStats.uiSubmittedColoredDrawCalls;
        }
    }

    vkCmdEndRenderPass(cmd);
}

UiRenderStage::~UiRenderStage() = default;
