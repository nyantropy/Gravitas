#include "ProfileAccumulator.h"
#include <iomanip>
#include <iostream>

void ProfileAccumulator::printProfile() const
{
    if (frameCount <= 0)
        return;

    const float inv = 1.0f / static_cast<float>(frameCount);

    const auto printRow = [](const char* label, float avgMs, float maxMs)
    {
        std::cout << std::left << std::setw(12) << label << std::right << std::setw(6) << std::fixed
                  << std::setprecision(2) << avgMs << " / " << std::setw(6) << maxMs << '\n';
    };
    const auto printCounter = [](const char* label, float avgValue, uint32_t lastValue)
    {
        std::cout << std::left << std::setw(22) << label << std::right << std::setw(10) << std::fixed
                  << std::setprecision(1) << avgValue << " avg/frame | last " << lastValue << '\n';
    };
    const auto printOptionalRow = [&](const char* label, float avgMs, float maxMs)
    {
        if (avgMs <= 0.0f && maxMs <= 0.0f)
            return;
        printRow(label, avgMs, maxMs);
    };

    std::cout << "\n=== FRAME PROFILE (5s window, avg / max) ===\n";
    std::cout << "Samples: " << frameCount << " | Window FPS: " << std::fixed << std::setprecision(0)
              << (elapsedSeconds <= 0.0f ? 0.0f : static_cast<float>(frameCount) / elapsedSeconds)
              << " | Frame dt: " << std::setprecision(2) << (elapsedSeconds * 1000.0f / static_cast<float>(frameCount))
              << " / " << max.frameTimeMs << " ms"
              << " | CPU frame: " << (sum.frameCpuMs * inv) << " / " << max.frameCpuMs << " ms";
    if (max.gpuFrameMs > 0.0f)
    {
        std::cout << " | GPU: " << (sum.gpuFrameMs * inv) << " / " << max.gpuFrameMs << " ms";
    }
    std::cout << '\n';

    std::cout << "\n--- CPU ---\n";
    printRow("Sim:", sum.simulationCpuMs * inv, max.simulationCpuMs);
    printRow("Controllers:", sum.controllerCpuMs * inv, max.controllerCpuMs);
    printRow("Snapshot:", sum.snapshotBuildCpuMs * inv, max.snapshotBuildCpuMs);
    printRow("Visibility:", sum.visibilityCpuMs * inv, max.visibilityCpuMs);
    printRow("Extract:", sum.renderExtractCpuMs * inv, max.renderExtractCpuMs);
    printRow("Sort:", sum.renderExtractSortCpuMs * inv, max.renderExtractSortCpuMs);
    printRow("UI:", sum.uiCpuMs * inv, max.uiCpuMs);
    printRow("Submit:", sum.renderSubmitCpuMs * inv, max.renderSubmitCpuMs);

    std::cout << "\n--- SUBMIT / BACKEND ---\n";
    printRow("Wrapper:", sum.renderSubmitCpuMs * inv, max.renderSubmitCpuMs);
    printRow("Backend:", sum.backendFrameCpuMs * inv, max.backendFrameCpuMs);
    printRow("FenceWait:", sum.backendFenceWaitCpuMs * inv, max.backendFenceWaitCpuMs);
    printRow("Acquire:", sum.backendAcquireCpuMs * inv, max.backendAcquireCpuMs);
    printRow("ImageWait:", sum.backendImageWaitCpuMs * inv, max.backendImageWaitCpuMs);
    printRow("ObjWrite:", sum.backendObjectWriteCpuMs * inv, max.backendObjectWriteCpuMs);
    printRow("FenceReset:", sum.backendFenceResetCpuMs * inv, max.backendFenceResetCpuMs);
    printRow("CmdReset:", sum.backendCmdResetCpuMs * inv, max.backendCmdResetCpuMs);
    printRow("CmdRecord:", sum.backendCmdRecordCpuMs * inv, max.backendCmdRecordCpuMs);
    printRow("CmdBegin:", sum.backendCmdBeginCpuMs * inv, max.backendCmdBeginCpuMs);
    printRow("FrameGraph:", sum.backendFrameGraphCpuMs * inv, max.backendFrameGraphCpuMs);
    printRow("Barriers:", sum.backendFrameGraphBarrierCpuMs * inv, max.backendFrameGraphBarrierCpuMs);
    printRow("SceneRec:", sum.backendSceneRecordCpuMs * inv, max.backendSceneRecordCpuMs);
    printRow("PartRec:", sum.backendParticleRecordCpuMs * inv, max.backendParticleRecordCpuMs);
    printRow("UiRec:", sum.backendUiRecordCpuMs * inv, max.backendUiRecordCpuMs);
    printOptionalRow(
        "PrevScene:", sum.backendEditorPreviewSceneRecordCpuMs * inv, max.backendEditorPreviewSceneRecordCpuMs);
    printOptionalRow(
        "PrevPart:", sum.backendEditorPreviewParticleRecordCpuMs * inv, max.backendEditorPreviewParticleRecordCpuMs);
    printOptionalRow("Upscale:", sum.backendUpscaleRecordCpuMs * inv, max.backendUpscaleRecordCpuMs);
    printOptionalRow("OtherRec:", sum.backendOtherRecordCpuMs * inv, max.backendOtherRecordCpuMs);
    printRow("CmdEnd:", sum.backendCmdEndCpuMs * inv, max.backendCmdEndCpuMs);
    printRow("QueueSub:", sum.backendQueueSubmitCpuMs * inv, max.backendQueueSubmitCpuMs);
    printRow("Present:", sum.backendPresentCpuMs * inv, max.backendPresentCpuMs);
    printCounter("Draw calls:", sum.drawCalls * inv, max.drawCalls);
    printCounter("Pipeline binds:", sum.pipelineBinds * inv, max.pipelineBinds);
    printCounter("Descriptor binds:", sum.descriptorBinds * inv, max.descriptorBinds);
    printCounter("Pipeline switches:", sum.pipelineSwitches * inv, max.pipelineSwitches);
    printCounter("Texture switches:", sum.textureSwitches * inv, max.textureSwitches);
    printCounter("Batch cache hits:", sum.sceneBatchCacheHit * inv, max.sceneBatchCacheHit);
    printCounter("Prepared batches:", sum.scenePreparedBatchCount * inv, max.scenePreparedBatchCount);
    printCounter("Instance slots:", sum.sceneInstanceSlotCount * inv, max.sceneInstanceSlotCount);
    printCounter("Object uploads:", sum.objectUploadCommandCount * inv, max.objectUploadCommandCount);
    printCounter("Object writes:", sum.backendObjectWrites * inv, max.backendObjectWrites);
    printCounter("Object write bytes:", sum.backendObjectWriteBytes * inv, max.backendObjectWriteBytes);
    std::cout << "Present mode: " << max.backendPresentMode << '\n';
    const bool screenshotActive = sum.screenshotRequestedCount > 0 || sum.screenshotScheduledCount > 0 ||
                                  sum.screenshotCompletedCount > 0 || sum.screenshotSkippedCount > 0 ||
                                  max.screenshotPendingGpuCount > 0 || max.screenshotPendingWriteCount > 0;
    if (screenshotActive)
    {
        std::cout << "\n--- SCREENSHOT ---\n";
        printRow("Schedule:", sum.screenshotScheduleCpuMs * inv, max.screenshotScheduleCpuMs);
        printRow("Poll:", sum.screenshotPollCpuMs * inv, max.screenshotPollCpuMs);
        printRow("Readback:", sum.screenshotReadbackCpuMs * inv, max.screenshotReadbackCpuMs);
        std::cout << "Requests/Scheduled/Completed/Skipped: " << sum.screenshotRequestedCount << " / "
                  << sum.screenshotScheduledCount << " / " << sum.screenshotCompletedCount << " / "
                  << sum.screenshotSkippedCount << '\n';
        std::cout << "Pending GPU/Write max: " << max.screenshotPendingGpuCount << " / "
                  << max.screenshotPendingWriteCount << " | Readback bytes: " << sum.screenshotReadbackBytes << '\n';
    }
    if (max.gpuTimingAvailable > 0)
    {
        std::cout << "\n--- GPU ---\n";
        printRow("Frame:", sum.gpuFrameMs * inv, max.gpuFrameMs);
        printRow("Scene:", sum.sceneGpuMs * inv, max.sceneGpuMs);
        printRow("Particles:", sum.particleGpuMs * inv, max.particleGpuMs);
        printRow("UI:", sum.uiGpuMs * inv, max.uiGpuMs);
    }
    std::cout.flush();
}
