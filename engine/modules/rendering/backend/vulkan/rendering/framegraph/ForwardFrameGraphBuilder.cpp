#include "ForwardFrameGraphBuilder.h"
#include "threading/ThreadPool.h"
#include "output/IFrameOutputTarget.h"
#include "VulkanBackendContext.h"
#include "DescriptorSetManager.h"
#include "UiRenderStage.h"
#include "UpscaleRenderStage.h"
#include "ParticleRenderStage.h"
#include "SceneRenderStage.h"
#include "LightingPreparationStage.h"
#include "RenderResourceManager.h"
#include "GtsFrameStats.h"
#include "GtsFrameGraph.h"
#include "Attachment.h"

#include <cassert>
#include <memory>
#include <string>
#include <vector>

ForwardFrameGraphStageRefs ForwardFrameGraphBuilder::build(GtsFrameGraph&                      graph,
                                                           const ForwardFrameGraphBuildConfig& config)
{
    const auto& images     = config.frameOutputTarget.getImages();
    const auto& imageViews = config.frameOutputTarget.getImageViews();
    const auto  format     = config.frameOutputTarget.getFormat();

    GtsResourceHandle outputHandle0 = GTS_INVALID_RESOURCE;
    for (uint32_t i = 0; i < static_cast<uint32_t>(images.size()); ++i)
    {
        GtsResourceHandle handle =
            graph.importResource(images[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED);
        graph.registerSwapchainHandle(i, handle);
        if (i == 0)
            outputHandle0 = handle;
    }

    GtsResourceHandle        sceneColorHandle = outputHandle0;
    std::vector<VkImageView> sceneColorViews(imageViews.begin(), imageViews.end());
    VkImageLayout            sceneColorInitialLayout = config.frameOutputTarget.getUiInitialLayout();
    VkImageLayout            sceneColorFinalLayout   = config.frameOutputTarget.getUiInitialLayout();
    DescriptorSetManager&    descriptorSetManager    = config.resources.getDescriptorSetManager();

    if (config.useInternalScaling)
    {
        assert(config.sceneColorAttachment != nullptr && "Internal scaling requires a scene color attachment");
        sceneColorHandle = graph.importResource(
            config.sceneColorAttachment->getImage(), VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED);
        sceneColorViews         = {config.sceneColorAttachment->getImageView()};
        sceneColorInitialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        sceneColorFinalLayout   = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }

    GtsResourceHandle depthHandle =
        graph.importResource(config.depthAttachment.getImage(), VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED);

    ForwardFrameGraphStageRefs refs;

    graph.addStage(std::make_unique<LightingPreparationStage>(config.resources));
    auto ownedScene = std::make_unique<SceneRenderStage>(config.resources,
                                                         config.threadPool,
                                                         config.backendContext,
                                                         descriptorSetManager,
                                                         sceneColorViews,
                                                         static_cast<uint32_t>(images.size()),
                                                         format,
                                                         config.sceneRenderExtent,
                                                         config.depthAttachment.getImageView(),
                                                         config.depthFormat,
                                                         sceneColorHandle,
                                                         depthHandle,
                                                         sceneColorFinalLayout);
    refs.sceneStage = ownedScene.get();
    graph.addStage(std::move(ownedScene));

    auto ownedParticles = std::make_unique<ParticleRenderStage>(config.resources,
                                                                config.backendContext,
                                                                descriptorSetManager,
                                                                sceneColorViews,
                                                                static_cast<uint32_t>(images.size()),
                                                                format,
                                                                config.sceneRenderExtent,
                                                                config.depthAttachment.getImageView(),
                                                                config.depthFormat,
                                                                sceneColorHandle,
                                                                depthHandle,
                                                                sceneColorInitialLayout,
                                                                sceneColorFinalLayout);
    refs.particleStage  = ownedParticles.get();
    graph.addStage(std::move(ownedParticles));

    GtsResourceHandle editorPreviewColorHandle = GTS_INVALID_RESOURCE;
    if (config.editorPreviewColorAttachment != nullptr && config.editorPreviewDepthAttachment != nullptr)
    {
        editorPreviewColorHandle = graph.importResource(
            config.editorPreviewColorAttachment->getImage(), VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED);
        GtsResourceHandle editorPreviewDepthHandle = graph.importResource(
            config.editorPreviewDepthAttachment->getImage(), VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED);

        std::vector<VkImageView> previewColorViews(images.size(), config.editorPreviewColorAttachment->getImageView());
        auto ownedPreviewScene = std::make_unique<SceneRenderStage>(config.resources,
                                                                    config.threadPool,
                                                                    config.backendContext,
                                                                    descriptorSetManager,
                                                                    previewColorViews,
                                                                    static_cast<uint32_t>(images.size()),
                                                                    format,
                                                                    config.editorPreviewColorAttachment->extent(),
                                                                    config.editorPreviewDepthAttachment->getImageView(),
                                                                    config.depthFormat,
                                                                    editorPreviewColorHandle,
                                                                    editorPreviewDepthHandle,
                                                                    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                                                    SceneRenderStage::DataSource::EditorPreview);
        graph.addStage(std::move(ownedPreviewScene));

        auto ownedPreviewParticles =
            std::make_unique<ParticleRenderStage>(config.resources,
                                                  config.backendContext,
                                                  descriptorSetManager,
                                                  previewColorViews,
                                                  static_cast<uint32_t>(images.size()),
                                                  format,
                                                  config.editorPreviewColorAttachment->extent(),
                                                  config.editorPreviewDepthAttachment->getImageView(),
                                                  config.depthFormat,
                                                  editorPreviewColorHandle,
                                                  editorPreviewDepthHandle,
                                                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                                  ParticleRenderStage::DataSource::EditorPreview);
        graph.addStage(std::move(ownedPreviewParticles));
    }

    if (config.useInternalScaling)
    {
        auto ownedUpscale = std::make_unique<UpscaleRenderStage>(config.backendContext,
                                                                 descriptorSetManager,
                                                                 config.sceneColorAttachment->getImageView(),
                                                                 config.sceneRenderExtent,
                                                                 format,
                                                                 sceneColorHandle,
                                                                 outputHandle0,
                                                                 config.frameOutputTarget.getUiInitialLayout());
        graph.addStage(std::move(ownedUpscale));
    }

    auto ownedUi = std::make_unique<UiRenderStage>(config.resources,
                                                   config.backendContext,
                                                   descriptorSetManager,
                                                   outputHandle0,
                                                   config.frameStats,
                                                   config.debugOverlayEnabled,
                                                   config.frameOutputTarget.getUiInitialLayout(),
                                                   config.frameOutputTarget.getUiFinalLayout(),
                                                   editorPreviewColorHandle);
    refs.uiStage = ownedUi.get();
    graph.addStage(std::move(ownedUi));

    graph.compile();
    return refs;
}
