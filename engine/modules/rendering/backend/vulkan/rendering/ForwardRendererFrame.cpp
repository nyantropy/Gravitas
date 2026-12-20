#include "ForwardRenderer.h"
#include "output/IFrameOutputTarget.h"
#include "ParticleRenderStage.h"
#include "SceneRenderStage.h"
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
#include "Attachment.hpp"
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

float ForwardRenderer::elapsedMs(std::chrono::steady_clock::time_point start, std::chrono::steady_clock::time_point end)
{
    return std::chrono::duration<float, std::milli>(end - start).count();
}

RenderViewportRect
ForwardRenderer::scaleViewportRect(const RenderViewportRect& viewport, VkExtent2D sourceExtent, VkExtent2D targetExtent)
{
    const float sourceWidth  = static_cast<float>(std::max(1u, sourceExtent.width));
    const float sourceHeight = static_cast<float>(std::max(1u, sourceExtent.height));
    const float targetWidth  = static_cast<float>(std::max(1u, targetExtent.width));
    const float targetHeight = static_cast<float>(std::max(1u, targetExtent.height));

    RenderViewportRect scaled{
        static_cast<int>(std::round(static_cast<float>(viewport.x) * targetWidth / sourceWidth)),
        static_cast<int>(std::round(static_cast<float>(viewport.y) * targetHeight / sourceHeight)),
        static_cast<int>(std::round(static_cast<float>(viewport.width) * targetWidth / sourceWidth)),
        static_cast<int>(std::round(static_cast<float>(viewport.height) * targetHeight / sourceHeight))};
    return scaled.clampedTo(static_cast<int>(targetExtent.width), static_cast<int>(targetExtent.height));
}

bool ForwardRenderer::tryConsumeScreenshotRequest(float dt)
{
    secondsSinceLastScreenshot += dt;

    if (!screenshotRequested)
        return false;

    if (screenshotsTaken >= config.maxScreenshotsPerRun)
    {
        if (!maxScreenshotWarningLogged)
        {
            std::cout << "Screenshot request ignored: maxScreenshotsPerRun reached." << std::endl;
            maxScreenshotWarningLogged = true;
        }
        minIntervalWarningLogged = false;
        screenshotRequested      = false;
        screenshotOutputDirectory.clear();
        return false;
    }

    if (secondsSinceLastScreenshot < config.minSecondsBetweenScreenshots)
    {
        if (!minIntervalWarningLogged)
        {
            std::cout << "Screenshot request ignored: minSecondsBetweenScreenshots not met." << std::endl;
            minIntervalWarningLogged = true;
        }
        screenshotRequested = false;
        screenshotOutputDirectory.clear();
        return false;
    }

    minIntervalWarningLogged = false;
    return true;
}

void ForwardRenderer::logHeadlessFrameDiagnostics(const std::vector<RenderCommand>& renderList) const
{
    if (!config.headless)
        return;

    const VkExtent2D outputExtent = frameOutputTarget ? frameOutputTarget->getExtent() : VkExtent2D{0, 0};

    std::cout << "[headless] frame=" << renderedFrameCount << " renderCommands=" << renderList.size()
              << " visibleObjects=" << frameStats.visibleObjects << " totalObjects=" << frameStats.totalObjects
              << " drawCalls=" << frameStats.drawCalls << " pipelineBinds=" << frameStats.pipelineBinds
              << " descriptorBinds=" << frameStats.descriptorBinds << " uiCommands=" << frameStats.uiCommandCount
              << " uiPrimitives=" << frameStats.uiPrimitiveCount << " uiVertices=" << frameStats.uiVertexCount
              << " uiSubmitted=" << frameStats.uiSubmittedDrawCalls
              << " uiSubmittedColored=" << frameStats.uiSubmittedColoredDrawCalls
              << " uiSubmittedTextured=" << frameStats.uiSubmittedTexturedDrawCalls
              << " uiSkipped=" << frameStats.uiSkippedDrawCalls << " output=" << outputExtent.width << "x"
              << outputExtent.height << " triangles=" << frameStats.triangleCount << std::endl;
}

void ForwardRenderer::renderFrame(float                                   dt,
                                  const std::vector<RenderCommand>&       renderList,
                                  const MaterialFrameData&                materialFrameData,
                                  const std::vector<ObjectUploadCommand>& objectUploads,
                                  const std::vector<CameraUploadCommand>& cameraUploads,
                                  const ParticleFrameData&                particleData,
                                  const RenderViewportRect&               sceneViewport,
                                  const UiCommandBuffer&                  uiBuffer,
                                  const EditorPreviewRenderData&          editorPreview,
                                  const GtsFrameStats&                    stats,
                                  const GtsModelFrameData&                modelData)
{
    const auto frameStart = std::chrono::steady_clock::now();
    renderedFrameCount += 1;

    // Store the pre-populated stats from the engine; triangleCount is
    // filled in after frameGraph.execute() inside recordCommandBuffer.
    // Command recording now stays in renderFrame().
    uint32_t previousTriangleCount = frameStats.triangleCount;
    frameStats                     = stats;
    frameStats.triangleCount       = previousTriangleCount;
    frameStats.backendPresentMode  = static_cast<uint32_t>(frameOutputTarget->getPresentMode());

    lastFrameTime += dt;

    const FrameResources& frame = frameManager->getFrame(currentFrame);

    // Wait for this frame's fence
    const auto fenceWaitStart = std::chrono::steady_clock::now();
    requireVulkanSuccess(vkWaitForFences(backendContext.device(), 1, &frame.inFlightFence, VK_TRUE, UINT64_MAX),
                         "failed to wait for frame fence");
    const auto fenceWaitEnd          = std::chrono::steady_clock::now();
    frameStats.backendFenceWaitCpuMs = std::chrono::duration<float, std::milli>(fenceWaitEnd - fenceWaitStart).count();

    screenshotManager.pollCompletedCaptures(frameStats);

    if (timestampManager)
    {
        const VulkanGpuTimestampResult gpuTiming = timestampManager->collectFrame(currentFrame);
        frameStats.gpuTimingSupported            = gpuTiming.supported ? 1u : 0u;
        frameStats.gpuTimingAvailable            = gpuTiming.available ? 1u : 0u;
        if (gpuTiming.available)
        {
            frameStats.gpuFrameMs    = gpuTiming.frameMs;
            frameStats.sceneGpuMs    = gpuTiming.sceneMs;
            frameStats.particleGpuMs = gpuTiming.particleMs;
            frameStats.uiGpuMs       = gpuTiming.uiMs;
        }
    }

    uploadCameraViews(cameraUploads);
    if (editorPreview.enabled)
        uploadCameraViews(editorPreview.cameraUploads);

    // Acquire frame output image
    const auto             acquireStart = std::chrono::steady_clock::now();
    FrameOutputBeginResult beginResult  = frameOutputTarget->beginFrame(currentFrame, frame.imageAvailableSemaphore);
    const auto             acquireEnd   = std::chrono::steady_clock::now();
    frameStats.backendAcquireCpuMs      = std::chrono::duration<float, std::milli>(acquireEnd - acquireStart).count();

    if (beginResult.imageIndex == UINT32_MAX)
    {
        frameOutputRecreateRequested = true;
        return;
    }

    const uint32_t imageIndex = beginResult.imageIndex;

    VkFence imageFence = frameManager->getImageFence(imageIndex);
    if (frameManager->getImagesInFlightCount() > imageIndex && imageFence != VK_NULL_HANDLE)
    {
        const auto imageWaitStart = std::chrono::steady_clock::now();
        requireVulkanSuccess(vkWaitForFences(backendContext.device(), 1, &imageFence, VK_TRUE, UINT64_MAX),
                             "failed to wait for output image fence");
        const auto imageWaitEnd = std::chrono::steady_clock::now();
        frameStats.backendImageWaitCpuMs =
            std::chrono::duration<float, std::milli>(imageWaitEnd - imageWaitStart).count();
    }

    // Object data is buffered per frame. Upload commands write the
    // active frame immediately and mark other frame slots stale; stale
    // slots are patched here when their frame becomes active.
    const auto objectWriteStart                 = std::chrono::steady_clock::now();
    frameStats.objectUploadCommandCount         = 0;
    frameStats.objectUploadBytes                = 0;
    frameStats.backendObjectWriteContiguousRuns = 0;
    frameStats.backendObjectWrites              = 0;
    frameStats.backendObjectWritesSkipped       = 0;
    uploadObjectData(objectUploads);
    if (editorPreview.enabled)
        uploadObjectData(editorPreview.objectUploads);
    frameStats.backendObjectWrites += resourceSystem->writePendingObjectDataForFrame(currentFrame);
    resourceSystem->flushObjectSSBO(currentFrame);
    frameStats.backendObjectWriteBytes = static_cast<uint32_t>(frameStats.backendObjectWrites * sizeof(ObjectUBO));
    const auto objectWriteEnd          = std::chrono::steady_clock::now();
    frameStats.backendObjectWriteCpuMs =
        std::chrono::duration<float, std::milli>(objectWriteEnd - objectWriteStart).count();

    // Reset & record command buffer
    const auto fenceResetStart = std::chrono::steady_clock::now();
    requireVulkanSuccess(vkResetFences(backendContext.device(), 1, &frame.inFlightFence),
                         "failed to reset frame fence");
    const auto fenceResetEnd = std::chrono::steady_clock::now();
    frameStats.backendFenceResetCpuMs =
        std::chrono::duration<float, std::milli>(fenceResetEnd - fenceResetStart).count();

    const auto cmdResetStart = std::chrono::steady_clock::now();
    requireVulkanSuccess(vkResetCommandBuffer(frame.commandBuffer, 0), "failed to reset frame commands");
    const auto cmdResetEnd          = std::chrono::steady_clock::now();
    frameStats.backendCmdResetCpuMs = std::chrono::duration<float, std::milli>(cmdResetEnd - cmdResetStart).count();

    const bool  captureScreenshot = tryConsumeScreenshotRequest(dt);
    std::string captureOutputDirectory;
    if (captureScreenshot)
        captureOutputDirectory = screenshotOutputDirectory;
    const uint32_t screenshotsScheduledBefore = frameStats.screenshotScheduledCount;

    const auto cmdRecordStart = std::chrono::steady_clock::now();
    try
    {

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

        const auto cmdBeginStart = std::chrono::steady_clock::now();
        requireVulkanSuccess(vkBeginCommandBuffer(frame.commandBuffer, &beginInfo),
                             "failed to begin recording command buffer!");
        const auto cmdBeginEnd          = std::chrono::steady_clock::now();
        frameStats.backendCmdBeginCpuMs = elapsedMs(cmdBeginStart, cmdBeginEnd);

        if (timestampManager)
            timestampManager->beginFrame(frame.commandBuffer, currentFrame);

        const VkExtent2D         outputExtent = frameOutputTarget->getExtent();
        const RenderViewportRect fullOutput =
            RenderViewportRect::full(static_cast<int>(outputExtent.width), static_cast<int>(outputExtent.height));
        const RenderViewportRect outputViewport =
            sceneViewport.valid()
                ? sceneViewport.clampedTo(static_cast<int>(outputExtent.width), static_cast<int>(outputExtent.height))
                : fullOutput;

        RenderViewportFrame viewportFrame;
        viewportFrame.outputViewport = outputViewport;
        viewportFrame.constrained =
            !(outputViewport.x == fullOutput.x && outputViewport.y == fullOutput.y &&
              outputViewport.width == fullOutput.width && outputViewport.height == fullOutput.height);

        if (useInternalScaling())
        {
            viewportFrame.sceneRenderViewport = scaleViewportRect(outputViewport, outputExtent, sceneRenderExtent);
        }
        else
        {
            viewportFrame.sceneRenderViewport = outputViewport.clampedTo(static_cast<int>(sceneRenderExtent.width),
                                                                         static_cast<int>(sceneRenderExtent.height));
        }

        frameGraph.provideData(renderList);
        frameGraph.provideData(materialFrameData);
        frameGraph.provideData(modelData);
        frameGraph.provideData(particleData);
        frameGraph.provideData(viewportFrame);
        frameGraph.provideData(uiBuffer);
        frameGraph.provideData(editorPreview);
        frameGraph.provideData(frameStats);
        frameGraph.execute(frame.commandBuffer, imageIndex, currentFrame);
        const GtsFrameGraphCpuMetrics& frameGraphMetrics   = frameGraph.getLastCpuMetrics();
        frameStats.backendFrameGraphCpuMs                  = frameGraphMetrics.totalCpuMs;
        frameStats.backendFrameGraphBarrierCpuMs           = frameGraphMetrics.barrierCpuMs;
        frameStats.backendSceneRecordCpuMs                 = frameGraphMetrics.sceneRecordCpuMs;
        frameStats.backendParticleRecordCpuMs              = frameGraphMetrics.particleRecordCpuMs;
        frameStats.backendUiRecordCpuMs                    = frameGraphMetrics.uiRecordCpuMs;
        frameStats.backendEditorPreviewSceneRecordCpuMs    = frameGraphMetrics.editorPreviewSceneRecordCpuMs;
        frameStats.backendEditorPreviewParticleRecordCpuMs = frameGraphMetrics.editorPreviewParticleRecordCpuMs;
        frameStats.backendUpscaleRecordCpuMs               = frameGraphMetrics.upscaleRecordCpuMs;
        frameStats.backendOtherRecordCpuMs                 = frameGraphMetrics.otherRecordCpuMs;

        if (timestampManager)
            timestampManager->endFrame(frame.commandBuffer, currentFrame);

        if (captureScreenshot)
        {
            screenshotManager.scheduleCapture(frame.commandBuffer,
                                              frameOutputTarget->getImages()[imageIndex],
                                              frameOutputTarget->getFormat(),
                                              frameOutputTarget->getExtent(),
                                              frameOutputTarget->getUiFinalLayout(),
                                              frame.inFlightFence,
                                              captureOutputDirectory,
                                              frameStats);
        }

        // Render stats are written by SceneRenderStage during execute — read them back.
        if (sceneStage)
        {
            frameStats.triangleCount           = sceneStage->getLastTriangleCount();
            frameStats.drawCalls               = sceneStage->getLastDrawCalls();
            frameStats.pipelineBinds           = sceneStage->getLastPipelineBinds();
            frameStats.descriptorBinds         = sceneStage->getLastDescriptorBinds();
            frameStats.pipelineSwitches        = sceneStage->getLastPipelineSwitches();
            frameStats.textureSwitches         = sceneStage->getLastTextureSwitches();
            frameStats.sceneBatchCacheHit      = sceneStage->getLastBatchCacheHit();
            frameStats.sceneBatchCacheMiss     = sceneStage->getLastBatchCacheMiss();
            frameStats.scenePreparedBatchCount = sceneStage->getLastPreparedBatchCount();
            frameStats.sceneInstanceSlotCount  = sceneStage->getLastInstanceSlotCount();
        }

        if (particleStage)
        {
            frameStats.particleCount     = particleStage->getLastParticleCount();
            frameStats.particleDrawCalls = particleStage->getLastDrawCalls();
            frameStats.drawCalls += frameStats.particleDrawCalls;
        }

        const auto cmdEndStart = std::chrono::steady_clock::now();
        requireVulkanSuccess(vkEndCommandBuffer(frame.commandBuffer), "failed to record command buffer!");
        const auto cmdEndEnd          = std::chrono::steady_clock::now();
        frameStats.backendCmdEndCpuMs = elapsedMs(cmdEndStart, cmdEndEnd);
    }
    catch (...)
    {
        if (captureScreenshot)
            screenshotManager.cancelCapturesForFence(frame.inFlightFence);
        throw;
    }
    const auto cmdRecordEnd          = std::chrono::steady_clock::now();
    frameStats.backendCmdRecordCpuMs = std::chrono::duration<float, std::milli>(cmdRecordEnd - cmdRecordStart).count();

    if (captureScreenshot)
    {
        const bool scheduled = frameStats.screenshotScheduledCount > screenshotsScheduledBefore;
        if (scheduled && config.headless)
            logHeadlessFrameDiagnostics(renderList);
        screenshotRequested = false;
        screenshotOutputDirectory.clear();
        if (scheduled)
        {
            ++screenshotsTaken;
            secondsSinceLastScreenshot = 0.0f;
        }
    }

    if (config.headless && diagnosticFramesLogged < 5)
    {
        logHeadlessFrameDiagnostics(renderList);
        diagnosticFramesLogged += 1;
    }

    // Submit command buffer
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    if (beginResult.waitSemaphore != VK_NULL_HANDLE)
    {
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores    = &beginResult.waitSemaphore;
        submitInfo.pWaitDstStageMask  = waitStages;
    }

    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers    = &frame.commandBuffer;

    VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
    if (frameOutputTarget->requiresRenderFinishedSemaphore())
    {
        renderFinishedSemaphore         = frameManager->getRenderFinishedSemaphore(imageIndex);
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores    = &renderFinishedSemaphore;
    }

    const auto submitStart = std::chrono::steady_clock::now();
    if (vkQueueSubmit(backendContext.graphicsQueue(), 1, &submitInfo, frame.inFlightFence) != VK_SUCCESS)
    {
        if (captureScreenshot)
            screenshotManager.cancelCapturesForFence(frame.inFlightFence);
        throw std::runtime_error("failed to submit draw command buffer!");
    }
    const auto submitEnd               = std::chrono::steady_clock::now();
    frameStats.backendQueueSubmitCpuMs = std::chrono::duration<float, std::milli>(submitEnd - submitStart).count();

    if (frameManager->getImagesInFlightCount() > imageIndex)
    {
        frameManager->setImageFence(imageIndex, frame.inFlightFence);
    }

    // fire the on frame ended event, currently non functional
    if (lastFrameTime >= frameInterval)
    {
        eventBus.emit(GtsFrameEndedEvent{dt, imageIndex});
        lastFrameTime -= frameInterval;
    }

    const auto presentStart = std::chrono::steady_clock::now();
    if (frameOutputTarget->endFrame(imageIndex, renderFinishedSemaphore))
        frameOutputRecreateRequested = true;
    const auto presentEnd          = std::chrono::steady_clock::now();
    frameStats.backendPresentCpuMs = std::chrono::duration<float, std::milli>(presentEnd - presentStart).count();

    currentFrame                 = (currentFrame + 1) % GraphicsConstants::MAX_FRAMES_IN_FLIGHT;
    const auto frameEnd          = std::chrono::steady_clock::now();
    frameStats.backendFrameCpuMs = std::chrono::duration<float, std::milli>(frameEnd - frameStart).count();
}

void ForwardRenderer::uploadCameraViews(std::span<const CameraUploadCommand> uploads)
{
    for (const auto& upload : uploads)
        resourceSystem->uploadCameraViewFrame(currentFrame,
                                              upload.cameraViewID,
                                              upload.viewMatrix,
                                              upload.projMatrix,
                                              upload.cameraWorldPosition,
                                              upload.lighting);
}

void ForwardRenderer::uploadObjectData(std::span<const ObjectUploadCommand> uploads)
{
    frameStats.objectUploadCommandCount += static_cast<uint32_t>(uploads.size());
    frameStats.objectUploadBytes += static_cast<uint32_t>(uploads.size() * sizeof(ObjectUBO));
    ssbo_id_type previous = 0;
    bool         first    = true;
    for (const auto& upload : uploads)
    {
        if (first || upload.objectSSBOSlot != previous + 1u)
            ++frameStats.backendObjectWriteContiguousRuns;
        first                 = false;
        previous              = upload.objectSSBOSlot;
        const uint32_t writes = resourceSystem->writeObjectDataForFrameAndMarkStale(
            currentFrame, upload.objectSSBOSlot, upload.modelMatrix, upload.uvTransform);
        frameStats.backendObjectWrites += writes;
        if (writes == 0)
            ++frameStats.backendObjectWritesSkipped;
    }
}
