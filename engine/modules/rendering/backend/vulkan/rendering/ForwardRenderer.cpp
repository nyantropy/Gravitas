#include "ForwardRenderer.h"
#include "UiRenderStage.h"
#include "GtsDebugOverlay.h"
#include "VulkanResult.h"
#include "DescriptorSetManager.h"
#include "VulkanContext.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>

#include "RendererConfig.h"
#include "VulkanBackendContext.h"
#include "Attachment.h"
#include "AttachmentConfig.h"
#include "RenderResourceManager.h"
#include "RenderCommandExtractor.h"
#include "GraphicsConstants.h"
#include "FormatUtil.h"
#include "FrameManager.h"
#include "ScreenshotManager.h"
#include "VulkanTimestampManager.h"
#include "threading/ThreadPool.h"
#include "GtsPlatformEventBus.h"
#include "GtsFrameEndedEvent.h"
#include "GtsEventTypes.h"
#include <UiCommand.h>
#include "GtsFrameStats.h"
#include "GtsFrameGraph.h"
#include "ForwardFrameGraphBuilder.h"
#include "ObjectUBO.h"
#include "output/HeadlessFrameOutputTarget.h"
#include "output/WindowedFrameOutputTarget.h"

bool ForwardRenderer::useInternalScaling() const
{
    return !config.headless && config.internalScalingEnabled;
}

void ForwardRenderer::buildFrameGraph()
{
    frameGraph.setTimestampManager(timestampManager.get());

    const ForwardFrameGraphBuildConfig buildConfig{*resourceSystem,
                                                   *threadPool,
                                                   backendContext,
                                                   *frameOutputTarget,
                                                   *depthAttachment,
                                                   sceneColorAttachment.get(),
                                                   editorPreviewColorAttachment.get(),
                                                   editorPreviewDepthAttachment.get(),
                                                   depthFormat,
                                                   sceneRenderExtent,
                                                   frameStats,
                                                   sceneColorFormat,
                                                   bloomAttachment.get(),
                                                   debugOverlayEnabled};

    const ForwardFrameGraphStageRefs stageRefs = ForwardFrameGraphBuilder::build(frameGraph, buildConfig);
    sceneStage                                 = stageRefs.sceneStage;
    particleStage                              = stageRefs.particleStage;
    uiStage                                    = stageRefs.uiStage;
}

void ForwardRenderer::createFrameResources()
{
    if (config.headless)
    {
        const std::vector<VkFormat> candidates{
            VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM};
        const VkFormat format = FormatUtil::findSupportedFormat(backendContext.physicalDevice(),
                                                                candidates,
                                                                VK_IMAGE_TILING_OPTIMAL,
                                                                VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
                                                                    VK_FORMAT_FEATURE_TRANSFER_SRC_BIT);
        frameOutputTarget     = std::make_unique<HeadlessFrameOutputTarget>(
            backendContext, config.renderWidth, config.renderHeight, format);
    }
    else
        frameOutputTarget = std::make_unique<WindowedFrameOutputTarget>(backendContext);
    backendContext.vulkanContext().registerFrameOutput(frameOutputTarget->getImageViews(),
                                                       frameOutputTarget->getFormat(),
                                                       frameOutputTarget->getExtent(),
                                                       frameOutputTarget->getPresentMode());
    sceneRenderExtent = useInternalScaling()
                            ? VkExtent2D{std::max(1u, config.renderWidth), std::max(1u, config.renderHeight)}
                            : frameOutputTarget->getExtent();
    sceneColorFormat  = frameOutputTarget->getFormat();
    if (config.hdrSceneColor)
        sceneColorFormat = FormatUtil::findSupportedFormat(
            backendContext.physicalDevice(),
            {VK_FORMAT_R16G16B16A16_SFLOAT},
            VK_IMAGE_TILING_OPTIMAL,
            VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT |
                VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);

    if (useInternalScaling() || config.hdrSceneColor)
    {
        AttachmentConfig colorConfig;
        colorConfig.width               = sceneRenderExtent.width;
        colorConfig.height              = sceneRenderExtent.height;
        colorConfig.format              = sceneColorFormat;
        colorConfig.tiling              = VK_IMAGE_TILING_OPTIMAL;
        colorConfig.imageUsageFlags =
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        colorConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        colorConfig.imageAspectFlags    = VK_IMAGE_ASPECT_COLOR_BIT;
        sceneColorAttachment            = std::make_unique<Attachment>(backendContext, colorConfig);
        if (config.hdrSceneColor)
        {
            colorConfig.width  = (sceneRenderExtent.width + 3) / 4;
            colorConfig.height = (sceneRenderExtent.height + 3) / 4;
            bloomAttachment    = std::make_unique<Attachment>(backendContext, colorConfig);
        }
    }
    const std::vector<VkFormat> depthCandidates{
        VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
    depthFormat = FormatUtil::findSupportedFormat(backendContext.physicalDevice(),
                                                  depthCandidates,
                                                  VK_IMAGE_TILING_OPTIMAL,
                                                  VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
    AttachmentConfig depthConfig;
    depthConfig.width               = sceneRenderExtent.width;
    depthConfig.height              = sceneRenderExtent.height;
    depthConfig.format              = depthFormat;
    depthConfig.tiling              = VK_IMAGE_TILING_OPTIMAL;
    depthConfig.imageUsageFlags =
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    depthConfig.memoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    depthConfig.imageAspectFlags    = VK_IMAGE_ASPECT_DEPTH_BIT;
    depthAttachment                 = std::make_unique<Attachment>(backendContext, depthConfig);
    frameManager                    = std::make_unique<FrameManager>(
        backendContext, frameOutputTarget->getImages().size(), frameOutputTarget->requiresRenderFinishedSemaphore());
    timestampManager = std::make_unique<VulkanTimestampManager>(
        backendContext, GraphicsConstants::MAX_FRAMES_IN_FLIGHT, config.enableGpuTimestamps);
    threadPool = std::make_unique<ThreadPool>();
    buildFrameGraph();
}

void ForwardRenderer::destroyFrameResources()
{
    try
    {
        screenshotManager.waitForPendingWork();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Screenshot drain failed during frame-resource teardown: " << e.what() << std::endl;
    }
    catch (...)
    {
        std::cerr << "Screenshot drain failed during frame-resource teardown: unknown error" << std::endl;
    }
    clearFrameGraph();
    threadPool.reset();
    frameManager.reset();
    timestampManager.reset();
    depthAttachment.reset();
    bloomAttachment.reset();
    sceneColorAttachment.reset();
    frameOutputTarget.reset();
    currentFrame = 0;
}

ForwardRenderer::ForwardRenderer(RendererConfig        config,
                                 VulkanBackendContext& backendContext,
                                 GtsPlatformEventBus&  eventBus)
    : config(config), backendContext(backendContext), screenshotManager(backendContext), eventBus(eventBus)
{
    resourceSystem = std::make_unique<RenderResourceManager>(backendContext);
    createFrameResources();
}

ForwardRenderer::~ForwardRenderer()
{
    const VkResult idle = vkDeviceWaitIdle(backendContext.device());
    if (idle != VK_SUCCESS)
        std::cerr << "Renderer teardown wait failed (VkResult " << idle << ")\n";
    clearFrameGraph();
    destroyEditorPreviewTarget();
    destroyFrameResources();
    resourceSystem.reset();
}

void ForwardRenderer::toggleDebugOverlay()
{
    debugOverlayEnabled = !debugOverlayEnabled;
    if (uiStage)
        uiStage->getDebugOverlay().setEnabled(debugOverlayEnabled);
}

void ForwardRenderer::cycleDebugOverlayPage()
{
    if (uiStage)
        uiStage->getDebugOverlay().nextPage();
}

void ForwardRenderer::requestScreenshot(const std::string& outputDirectory)
{
    screenshotRequested       = true;
    screenshotOutputDirectory = outputDirectory;
}

void ForwardRenderer::setRenderResolution(uint32_t width, uint32_t height)
{
    config.renderWidth  = std::max(1u, width);
    config.renderHeight = std::max(1u, height);
}

VkExtent2D ForwardRenderer::getSceneRenderExtent() const
{
    return sceneRenderExtent;
}

void ForwardRenderer::setInternalScalingEnabled(bool enabled)
{
    config.internalScalingEnabled = enabled;
}

void ForwardRenderer::releaseFrameResources()
{
    destroyFrameResources();
}

void ForwardRenderer::rebuildFrameResources()
{
    createFrameResources();
    frameOutputRecreateRequested = false;
}

bool ForwardRenderer::consumeFrameOutputRecreateRequested()
{
    const bool requested         = frameOutputRecreateRequested;
    frameOutputRecreateRequested = false;
    return requested;
}

GtsFrameStats ForwardRenderer::getLastFrameStats() const
{
    return frameStats;
}

RenderResourceManager* ForwardRenderer::getResourceSystem()
{
    return resourceSystem.get();
}

void ForwardRenderer::clearFrameGraph()
{
    frameGraph.clear();
    sceneStage    = nullptr;
    particleStage = nullptr;
    uiStage       = nullptr;
}
