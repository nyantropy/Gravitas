#include "RenderingRuntime.h"
#include "RenderingControllerContext.h"
#include "ModelFrameExtraction.h"
#include "../ecssetup/camera/input/CameraDefaultBindings.hpp"
#include "input/UiDefaultBindings.h"

#include <algorithm>
#include <any>
#include <chrono>
#include <utility>
#include <stdexcept>
#include <vector>

#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "EngineServiceRegistry.h"
#include "FrustumCullingStrategy.h"
#include "GtsCommand.h"
#include "ScreenshotCommand.h"
#include "RenderCommandPayloads.h"
#include "GtsFrameStats.h"
#include "GtsScene.h"
#include "ISceneFrameStats.h"
#include "IGtsGraphicsModule.hpp"
#include "IResourceProvider.hpp"
#include "InputBindingRegistry.h"
#include "MaterialBindingSystem.hpp"
#include "ParticleFrameData.h"
#include "ProfileAccumulator.h"
#include "DynamicMeshBindingSystem.hpp"
#include "RenderEngineCommands.h"
#include "GraphicsSettingsRequestCompletion.h"
#include "RenderGpuSystem.hpp"
#include "RenderPassVisibilityComponent.h"
#include "RenderPipeline.h"
#include "RenderViewportComponent.h"
#include "TimeContext.h"
#include "TransformSystem.h"
#include "UiCommand.h"
#include "UiSystem.h"

namespace gts::rendering
{
    RenderingRuntime::RenderingRuntime(bool                     frustumCullingEnabled,
                                       IGtsGraphicsModule&      graphics,
                                       FrameBuildModeSelector   frameBuildModeSelector,
                                       GraphicsSettingsCallback graphicsSettingsCallback)
        : graphics(graphics), frameBuildModeSelector(frameBuildModeSelector),
          graphicsSettingsCallback(std::move(graphicsSettingsCallback)),
          renderPipeline(
              std::make_unique<RenderPipeline>(std::make_unique<FrustumCullingStrategy>(frustumCullingEnabled))),
          uiSystem(std::make_unique<UiSystem>(graphics.getResourceProvider()))
    {
        if (frameBuildModeSelector == nullptr)
            throw std::invalid_argument("RenderingRuntime requires a frame-build selector");
    }

    RenderingRuntime::~RenderingRuntime() = default;

    const char* RenderingRuntime::name() const
    {
        return "rendering";
    }

    void RenderingRuntime::registerInputBindings(InputBindingRegistry& input)
    {
        gts::input::defaults::ui::install(input);
        gts::input::defaults::camera::install(input);
    }

    void RenderingRuntime::registerServices(EngineServiceRegistry& services)
    {
        services.registerService(*this);
        services.registerService(*uiSystem);
        if (IResourceProvider* provider = resources())
            services.registerService(*provider);
    }

    void RenderingRuntime::unregisterServices(EngineServiceRegistry& services)
    {
        services.unregisterService<IResourceProvider>();
        services.unregisterService<UiSystem>();
        services.unregisterService<RenderingRuntime>();
    }

    void RenderingRuntime::afterSceneUnload(EngineServiceRegistry&)
    {
        resetSceneState();
    }

    IResourceProvider* RenderingRuntime::resources()
    {
        return graphics.getResourceProvider();
    }

    UiSystem* RenderingRuntime::ui()
    {
        return uiSystem.get();
    }

    void RenderingRuntime::clearUi()
    {
        uiSystem->clear();
    }

    void RenderingRuntime::setUiEnabled(bool enabled)
    {
        uiEnabled = enabled;
        uiSystem->setEnabled(enabled);
    }

    bool RenderingRuntime::isUiEnabled() const
    {
        return uiEnabled;
    }

    void RenderingRuntime::resetSceneState()
    {
        renderPipeline->resetSceneState();
        modelFrame = {};
    }

    void RenderingRuntime::setVisibilityEnabled(bool enabled)
    {
        renderPipeline->setVisibilityEnabled(enabled);
    }

    void RenderingRuntime::setVisibilityFrozen(bool frozen)
    {
        renderPipeline->setVisibilityFrozen(frozen);
    }

    bool RenderingRuntime::applyExtensionCommand(const GtsExtensionCommand& command)
    {
        if (command.name == REQUEST_SCREENSHOT_COMMAND)
        {
            if (const auto* payload = std::any_cast<ScreenshotCommand>(&command.payload))
                graphics.requestScreenshot(payload->directory);
            return true;
        }

        if (command.name == SET_FRUSTUM_CULLING_ENABLED_COMMAND)
        {
            if (const auto* payload = std::any_cast<SetFrustumCullingEnabledCommand>(&command.payload))
            {
                if (graphicsSettingsCallback)
                {
                    auto settings = graphics.getRequestedGraphicsSettings();
                    settings.rendering.frustumCullingEnabled = payload->enabled;
                    const auto result = graphicsSettingsCallback(settings);
                    if (result.accepted() && pendingGraphicsRequest)
                    {
                        pendingGraphicsRequest->publish(GraphicsSettingsRequestStatus::Superseded,
                            "Superseded by a later graphics settings change.", graphics.getGraphicsRuntimeState());
                        pendingGraphicsRequest.reset();
                    }
                }
                else
                    setVisibilityEnabled(payload->enabled);
            }
            return true;
        }

        if (command.name == SET_FRUSTUM_FREEZE_COMMAND)
        {
            if (const auto* payload = std::any_cast<SetFrustumFreezeCommand>(&command.payload))
                setVisibilityFrozen(payload->frozen);
            return true;
        }

        if (command.name == APPLY_GRAPHICS_SETTINGS_COMMAND)
        {
            if (const auto* payload = std::any_cast<ApplyGraphicsSettingsCommand>(&command.payload))
            {
                const auto result = graphicsSettingsCallback
                    ? graphicsSettingsCallback(payload->settings)
                    : GraphicsSettingsApplyResult{GraphicsSettingsApplyStatus::Rejected,
                        "Graphics settings application service is unavailable."};
                const auto observed = graphics.getGraphicsRuntimeState();
                if (result.accepted() && pendingGraphicsRequest)
                {
                    pendingGraphicsRequest->publish(GraphicsSettingsRequestStatus::Superseded,
                        "Superseded by a later accepted graphics settings request.", observed);
                    pendingGraphicsRequest.reset();
                }
                if (payload->completion)
                {
                    const auto status = result.status == GraphicsSettingsApplyStatus::Rejected
                        ? GraphicsSettingsRequestStatus::Rejected
                        : result.status == GraphicsSettingsApplyStatus::Pending
                            ? GraphicsSettingsRequestStatus::Pending : GraphicsSettingsRequestStatus::Applied;
                    payload->completion->publish(status, result.message, observed);
                    if (status == GraphicsSettingsRequestStatus::Pending)
                        pendingGraphicsRequest = payload->completion;
                }
            }
            return true;
        }

        return false;
    }

    namespace
    {
        RenderViewportRect resolveSceneViewport(ECSWorld& world, int windowPixelWidth, int windowPixelHeight)
        {
            const RenderViewportRect fullViewport =
                RenderViewportRect::full(windowPixelWidth, windowPixelHeight);
            if (!world.hasAny<RenderViewportComponent>())
                return fullViewport;

            const RenderViewportComponent& viewport = world.getSingleton<RenderViewportComponent>();
            if (!viewport.sceneViewport.valid())
                return fullViewport;

            return viewport.sceneViewport.clampedTo(windowPixelWidth, windowPixelHeight);
        }
    }

    void RenderingRuntime::applySceneViewportMetrics(EcsControllerContext& ctx,
                                                     int windowPixelWidth,
                                                     int windowPixelHeight) const
    {
        const RenderViewportRect viewport = resolveSceneViewport(ctx.world, windowPixelWidth, windowPixelHeight);

        gts::rendering::controllerContext(ctx).sceneViewportPixelX      = static_cast<float>(viewport.x);
        gts::rendering::controllerContext(ctx).sceneViewportPixelY      = static_cast<float>(viewport.y);
        gts::rendering::controllerContext(ctx).sceneViewportPixelWidth  = static_cast<float>(viewport.width);
        gts::rendering::controllerContext(ctx).sceneViewportPixelHeight = static_cast<float>(viewport.height);
        gts::rendering::controllerContext(ctx).sceneViewportAspectRatio = viewport.aspect();
    }

    void RenderingRuntime::dispatchUiInput(const InputBindingRegistry* input,
                                           int windowPixelWidth,
                                           int windowPixelHeight,
                                           uint64_t frameId)
    {
        UiInputFrame frame;
        if (input != nullptr)
        {
            const float width = std::max(1.0f, static_cast<float>(windowPixelWidth));
            const float height = std::max(1.0f, static_cast<float>(windowPixelHeight));
            frame.pointerX = std::clamp(static_cast<float>(input->mouseX()) / width, 0.0f, 1.0f);
            frame.pointerY = std::clamp(static_cast<float>(input->mouseY()) / height, 0.0f, 1.0f);
            const char* primaryAction =
                input->isContextActive("engine.tools") ? "engine.tools_select" : "engine.ui_primary";
            frame.primaryDown = input->isHeld(primaryAction);
            frame.primaryPressed = input->isPressed(primaryAction);
            frame.primaryReleased = input->isReleased(primaryAction);
            frame.cancelPressed = input->isPressed("engine.ui_cancel");
            frame.navigationUpPressed = input->isPressed("engine.ui_nav_up");
            frame.navigationDownPressed = input->isPressed("engine.ui_nav_down");
            frame.navigationLeftPressed = input->isPressed("engine.ui_nav_left");
            frame.navigationRightPressed = input->isPressed("engine.ui_nav_right");
            frame.navigationNextPressed = input->isPressed("engine.ui_nav_next");
            frame.navigationPreviousPressed = input->isPressed("engine.ui_nav_previous");
            frame.navigationSubmitPressed = input->isPressed("engine.ui_submit");
            frame.scrollX = static_cast<float>(input->scrollX());
            frame.scrollY = static_cast<float>(input->scrollY());
        }

        uiSystem->dispatchInput(frame, frameId);
    }

    void RenderingRuntime::renderFrame(float dt,
                                       GtsScene& activeScene,
                                       const TimeContext& time,
                                       uint32_t simulationTickCount,
                                       float simulationCpuMs,
                                       float controllerCpuMs,
                                       float frameCpuMs,
                                       uint32_t extraControllerSystemCount,
                                       int windowPixelWidth,
                                       int windowPixelHeight,
                                       ProfileAccumulator& profiler)
    {
        ECSWorld& world = activeScene.getWorld();
        const RenderViewportRect sceneViewport = resolveSceneViewport(world, windowPixelWidth, windowPixelHeight);

        GtsFrameStats stats;
        stats.fps                   = (dt > 0.0f) ? 1.0f / dt : 0.0f;
        stats.frameTimeMs           = dt * 1000.0f;
        stats.visibleObjects        = static_cast<uint32_t>(renderPipeline->getExtractor().getLastVisibleRenderables());
        stats.totalObjects          = static_cast<uint32_t>(renderPipeline->getExtractor().getLastTotalRenderables());
        stats.controllerSystemCount =
            static_cast<uint32_t>(world.getControllerSystemCount()) + extraControllerSystemCount;
        stats.simulationSystemCount = static_cast<uint32_t>(world.getSimulationSystemCount());
        const auto renderMetrics    = RenderGpuSystem::getLastMetrics();
        const auto transformMetrics = gts::transform::TransformSystem::getLastMetrics();
        const auto dynamicMeshMetrics = DynamicMeshBindingSystem::getLastMetrics();
        stats.renderGpuUpdatedCount = renderMetrics.updatedRenderables;
        stats.renderGpuTotalCount = renderMetrics.totalRenderables;
        stats.renderGpuVersionMatchCount = renderMetrics.readyVersionMatches;
        stats.renderGpuUnallocatedSlotCount = renderMetrics.skippedUnallocatedSlots;
        stats.renderGpuSnapshotDirtyEnqueueCount = renderMetrics.snapshotDirtyEnqueues;
        stats.renderGpuFullScanVisitedCount = renderMetrics.fullScanRenderablesVisited;
        stats.renderGpuQueuedCount = renderMetrics.queuedRenderables;
        stats.renderGpuQueueDrainedCount = renderMetrics.queuedEntriesDrained;
        stats.renderGpuStaleSkippedCount = renderMetrics.staleQueueEntriesSkipped;
        stats.renderGpuMissingComponentSkippedCount = renderMetrics.missingComponentEntriesSkipped;
        stats.renderGpuUnchangedSkippedCount = renderMetrics.unchangedVersionsSkipped;
        stats.renderGpuChangedSyncCount = renderMetrics.changedTransformsSynchronized;
        stats.renderGpuMatrixCopyCount = renderMetrics.modelMatricesCopied;
        stats.renderGpuObjectUploadRequestCount = renderMetrics.objectUploadRequests;
        stats.renderGpuDuplicateQueueAttemptCount = renderMetrics.duplicateQueueAttempts;
        stats.renderGpuQueueDeduplicationCount = renderMetrics.queueDeduplications;
        stats.renderGpuObjectSlotLookupFailureCount = renderMetrics.objectSlotLookupFailures;
        stats.renderGpuSyncWorkItemCount = renderMetrics.syncWorkItems;
        stats.renderGpuSyncBatchCount = renderMetrics.syncBatches;
        stats.renderGpuSyncMaxBatchSize = renderMetrics.syncMaxBatchSize;
        stats.renderGpuSyncAverageBatchSize = renderMetrics.syncAverageBatchSize;
        stats.renderGpuSyncStateUpdateCount = renderMetrics.syncStateUpdates;
        stats.renderGpuSyncSnapshotInvalidationCount = renderMetrics.syncSnapshotInvalidations;
        stats.renderGpuEcsLookupGatherCount = renderMetrics.ecsLookupsDuringGather;
        stats.renderGpuEcsLookupPublishCount = renderMetrics.ecsLookupsDuringPublish;
        stats.renderGpuCpuMs        = renderMetrics.cpuTimeMs;
        stats.renderGpuScanCompareCpuMs = renderMetrics.scanAndCompareCpuMs;
        stats.renderGpuModelSyncCpuMs = renderMetrics.modelSyncCpuMs;
        stats.renderGpuCandidateDiscoveryCpuMs = renderMetrics.candidateDiscoveryCpuMs;
        stats.renderGpuInputGatherCpuMs = renderMetrics.inputGatherCpuMs;
        stats.renderGpuValidationCpuMs = renderMetrics.validationCpuMs;
        stats.renderGpuVersionCheckCpuMs = renderMetrics.versionCheckCpuMs;
        stats.renderGpuBatchProcessingCpuMs = renderMetrics.batchProcessingCpuMs;
        stats.renderGpuOutputMergeCpuMs = renderMetrics.outputMergeCpuMs;
        stats.renderGpuMatrixCopyCpuMs = renderMetrics.matrixCopyCpuMs;
        stats.renderGpuObjectUploadEnqueueCpuMs = renderMetrics.objectUploadEnqueueCpuMs;
        stats.renderGpuSnapshotInvalidationCpuMs = renderMetrics.snapshotInvalidationCpuMs;
        stats.renderGpuQueueCleanupCpuMs = renderMetrics.queueCleanupCpuMs;
        stats.dynamicMeshQueuedCount = dynamicMeshMetrics.queuedMeshes;
        stats.dynamicMeshCandidateCount = dynamicMeshMetrics.candidateEntities;
        stats.dynamicMeshUnchangedSkippedCount = dynamicMeshMetrics.unchangedMeshesSkipped;
        stats.dynamicMeshFailedVersionSkippedCount = dynamicMeshMetrics.failedVersionsSkipped;
        stats.dynamicMeshChangedCount = dynamicMeshMetrics.changedMeshesProcessed;
        stats.dynamicMeshInvalidCount = dynamicMeshMetrics.invalidMeshes;
        stats.dynamicMeshGpuAllocationCount = dynamicMeshMetrics.gpuMeshAllocations;
        stats.dynamicMeshGpuReallocationCount = dynamicMeshMetrics.gpuMeshReallocations;
        stats.dynamicMeshInPlaceUpdateCount = dynamicMeshMetrics.inPlaceGpuUpdates;
        stats.dynamicMeshResourceRecreatedCount = dynamicMeshMetrics.meshResourcesRecreated;
        stats.dynamicMeshInvalidationCount = dynamicMeshMetrics.renderablesInvalidated;
        stats.dynamicMeshBoundsRecomputedCount = dynamicMeshMetrics.boundsRecomputed;
        stats.dynamicMeshNormalsGeneratedCount = dynamicMeshMetrics.normalsGenerated;
        stats.dynamicMeshTangentsGeneratedCount = dynamicMeshMetrics.tangentsGenerated;
        stats.dynamicMeshVerticesProcessed = dynamicMeshMetrics.verticesProcessed;
        stats.dynamicMeshIndicesProcessed = dynamicMeshMetrics.indicesProcessed;
        stats.dynamicMeshCpuBytesCopied = dynamicMeshMetrics.cpuBytesCopied;
        stats.dynamicMeshVertexBytesUploaded = dynamicMeshMetrics.vertexBytesUploaded;
        stats.dynamicMeshIndexBytesUploaded = dynamicMeshMetrics.indexBytesUploaded;
        stats.dynamicMeshVertexBytesAllocated = dynamicMeshMetrics.vertexBytesAllocated;
        stats.dynamicMeshIndexBytesAllocated = dynamicMeshMetrics.indexBytesAllocated;
        stats.dynamicMeshCandidateDiscoveryCpuMs = dynamicMeshMetrics.candidateDiscoveryCpuMs;
        stats.dynamicMeshVersionCheckCpuMs = dynamicMeshMetrics.versionCheckCpuMs;
        stats.dynamicMeshValidationCpuMs = dynamicMeshMetrics.validationCpuMs;
        stats.dynamicMeshBoundsCpuMs = dynamicMeshMetrics.boundsCpuMs;
        stats.dynamicMeshGeometryPreparationCpuMs = dynamicMeshMetrics.geometryPreparationCpuMs;
        stats.dynamicMeshTemporaryCopyCpuMs = dynamicMeshMetrics.temporaryCopyCpuMs;
        stats.dynamicMeshResourceAllocationCpuMs = dynamicMeshMetrics.resourceAllocationCpuMs;
        stats.dynamicMeshVertexUploadCpuMs = dynamicMeshMetrics.vertexUploadCpuMs;
        stats.dynamicMeshIndexUploadCpuMs = dynamicMeshMetrics.indexUploadCpuMs;
        stats.dynamicMeshPublicationCpuMs = dynamicMeshMetrics.publicationCpuMs;
        stats.dynamicMeshInvalidationCpuMs = dynamicMeshMetrics.invalidationCpuMs;
        stats.dynamicMeshCleanupCpuMs = dynamicMeshMetrics.cleanupCpuMs;
        stats.transformQueuedCount = transformMetrics.queuedTransforms;
        stats.transformProcessedCount = transformMetrics.processedTransforms;
        stats.transformUpdatedCount = transformMetrics.updatedWorldTransforms;
        stats.transformChangedRootCount = transformMetrics.changedRoots;
        stats.transformWorkItemCount = transformMetrics.workItems;
        stats.transformBatchCount = transformMetrics.batches;
        stats.transformHierarchyLevelCount = transformMetrics.hierarchyLevels;
        stats.transformMaxBatchSize = transformMetrics.maxBatchSize;
        stats.transformDuplicateWorkRemovedCount = transformMetrics.duplicateWorkRemoved;
        stats.transformAverageBatchSize = transformMetrics.averageBatchSize;
        stats.transformResolveCpuMs = transformMetrics.cpuTimeMs;
        stats.transformWorkCollectionCpuMs = transformMetrics.workCollectionCpuMs;
        stats.transformHierarchySchedulingCpuMs = transformMetrics.hierarchySchedulingCpuMs;
        stats.transformInputGatherCpuMs = transformMetrics.inputGatherCpuMs;
        stats.transformMatrixCalculationCpuMs = transformMetrics.matrixCalculationCpuMs;
        stats.transformChangedListEmissionCpuMs = transformMetrics.changedListEmissionCpuMs;
        stats.transformQueueChildrenCpuMs = transformMetrics.queueChildrenCpuMs;
        stats.transformResolveWorldCpuMs = transformMetrics.resolveWorldCpuMs;
        stats.transformPublishWorldCpuMs = transformMetrics.publishWorldCpuMs;
        stats.simulationTickCount   = simulationTickCount;
        stats.simulationCpuMs       = simulationCpuMs;
        stats.controllerCpuMs       = controllerCpuMs;
        stats.frameCpuMs            = frameCpuMs;
        stats.frameIndex            = time.frame;
        auto* sceneFrameStats = dynamic_cast<ISceneFrameStats*>(&activeScene);
        if (sceneFrameStats != nullptr)
            sceneFrameStats->populateFrameStats(stats);

        const FrameBuildMode frameBuildMode = frameBuildModeSelector(world.getCurrentExecutionSelection());

        static const std::vector<RenderCommand> emptyRenderList;
        static const MaterialFrameData emptyMaterialFrameData;
        const std::vector<RenderCommand>* renderList = &emptyRenderList;
        const MaterialFrameData* materialFrameData = &emptyMaterialFrameData;
        if (frameBuildMode == FrameBuildMode::FullWorld)
        {
            renderList = &renderPipeline->build(world);
            modelFrame = extractModelFrame(world, renderPipeline->getLatestSnapshot().cameraViewID, resources(), renderPipeline->getLatestSnapshot().cameraViewMatrix);
            materialFrameData = &renderPipeline->getLatestSnapshot().materialFrameData;
        }
        else if (frameBuildMode == FrameBuildMode::CachedWorldFrame)
        {
            renderList = &renderPipeline->getExtractor().getLastCommands();
            materialFrameData = &renderPipeline->getLatestSnapshot().materialFrameData;
        }

        static const UiCommandBuffer emptyUiBuffer;
        const UiCommandBuffer* uiBuffer = &emptyUiBuffer;
        static const EditorPreviewRenderData emptyEditorPreview;
        EditorPreviewRenderData* editorPreview = nullptr;
        if (world.hasAny<EditorPreviewRenderComponent>())
        {
            editorPreview = &world.getSingleton<EditorPreviewRenderComponent>().data;
            if (editorPreview->enabled)
            {
                editorPreview->width = std::max(1u, editorPreview->width);
                editorPreview->height = std::max(1u, editorPreview->height);
                editorPreview->viewport =
                    RenderViewportRect::full(static_cast<int>(editorPreview->width),
                                             static_cast<int>(editorPreview->height));
                editorPreview->colorTextureID =
                    graphics.ensureEditorPreviewTarget(editorPreview->width, editorPreview->height);
            }
            else
            {
                graphics.releaseEditorPreviewTarget();
                editorPreview->colorTextureID = 0;
            }
        }
        else
        {
            graphics.releaseEditorPreviewTarget();
        }

        if (uiEnabled && frameBuildMode != FrameBuildMode::None)
        {
            uiSystem->setEnabled(true);
            uiSystem->updateBindings();
            uiSystem->updateAnimations(dt);
            uiBuffer = &uiSystem->extractCommandsRef(windowPixelWidth, windowPixelHeight);
        }
        else
        {
            uiSystem->setEnabled(false);
        }

        ParticleFrameData emptyParticleData;
        const ParticleFrameData& particleData = world.hasAny<ParticleFrameDataComponent>()
            ? world.getSingleton<ParticleFrameDataComponent>().frameData
            : emptyParticleData;
        const RenderPassVisibilityComponent passVisibility = world.hasAny<RenderPassVisibilityComponent>()
            ? world.getSingleton<RenderPassVisibilityComponent>()
            : RenderPassVisibilityComponent::allVisible();

        const std::vector<RenderCommand>& submittedRenderList =
            passVisibility.renderScene ? *renderList : emptyRenderList;
        const MaterialFrameData& submittedMaterialFrameData =
            passVisibility.renderScene ? *materialFrameData : emptyMaterialFrameData;
        const ParticleFrameData& submittedParticleData =
            passVisibility.renderParticles && frameBuildMode == FrameBuildMode::FullWorld
                ? particleData
                : emptyParticleData;

        const auto& pipelineMetrics  = renderPipeline->getLastPipelineMetrics();
        const auto extractorMetrics  = renderPipeline->getExtractor().getLastMetrics();
        const auto& snapMetrics      = renderPipeline->getSnapshotBuilder().getLastMetrics();
        const auto uiMetrics         = uiSystem->getLastMetrics();

        stats.snapshotBuildCpuMs     = pipelineMetrics.snapshotBuildCpuMs;
        stats.visibilityCpuMs        = pipelineMetrics.visibilityCpuMs;
        stats.renderExtractCpuMs     = extractorMetrics.extractCpuMs;
        stats.renderExtractSortCpuMs = extractorMetrics.sortCpuMs;

        stats.snapshotStaticCount  = snapMetrics.staticRenderableCount;
        stats.snapshotDynamicCount = snapMetrics.dynamicRenderableCount;
        stats.snapshotDirtyCount   = snapMetrics.dirtyUpdatedCount;
        stats.snapshotReusedCount  = snapMetrics.reusedCount;
        stats.snapshotUpdateWorkItemCount = snapMetrics.updateWorkItems;
        stats.snapshotUpdateBatchCount = snapMetrics.updateBatches;
        stats.snapshotRefreshedEntryCount = snapMetrics.refreshedEntries;
        stats.snapshotFullRebuildCount = snapMetrics.fullRebuilds;
        stats.snapshotStorageReallocationCount = snapMetrics.storageReallocations;
        stats.snapshotMaxBatchSize = snapMetrics.maxBatchSize;
        stats.snapshotAverageBatchSize = snapMetrics.averageBatchSize;
        stats.snapshotDirtyCollectionCpuMs = snapMetrics.dirtyCollectionCpuMs;
        stats.snapshotInputGatherCpuMs = snapMetrics.inputGatherCpuMs;
        stats.snapshotEntryRefreshCpuMs = snapMetrics.entryRefreshCpuMs;
        stats.snapshotAggregateMergeCpuMs = snapMetrics.aggregateMergeCpuMs;

        stats.uiLayoutCpuMs     = uiMetrics.layoutMs;
        stats.uiVisualCpuMs     = uiMetrics.visualMs;
        stats.uiCommandCpuMs    = uiMetrics.commandBuildMs;
        stats.uiCpuMs           = uiMetrics.layoutMs + uiMetrics.visualMs + uiMetrics.commandBuildMs;
        stats.uiNodeCount       = uiMetrics.nodeCount;
        stats.uiPrimitiveCount  = uiMetrics.primitiveCount;
        stats.uiCommandCount    = uiMetrics.commandCount;
        stats.uiVertexCount     = uiMetrics.vertexCount;
        stats.uiIndexCount      = uiMetrics.indexCount;
        stats.uiCommandCacheHit = uiMetrics.commandCacheHit;

        stats.totalObjects              = extractorMetrics.totalRenderables;
        stats.visibleObjects            = extractorMetrics.visibleRenderables;
        stats.renderCommandVisitedCount = extractorMetrics.visitedRenderables;
        stats.renderCommandTotalCount   = extractorMetrics.cachedCommands;
        stats.renderCommandUpdatedCount = extractorMetrics.updatedCommands;
        stats.renderCommandSortedCount  = extractorMetrics.sortedThisFrame ? 1u : 0u;
        const auto materialMetrics = MaterialBindingSystem::getLastMetrics();
        stats.materialQueuedCount = materialMetrics.queuedMaterials;
        stats.materialSynchronizedCount = materialMetrics.synchronizedMaterials;
        stats.materialUserInvalidationCount = materialMetrics.userInvalidations;
        stats.materialFallbackSubstitutionCount = materialMetrics.fallbackSubstitutions;
        stats.materialReferenceAddCount = materialMetrics.referenceAdds;
        stats.materialReferenceRemoveCount = materialMetrics.referenceRemoves;
        stats.materialFullScanCount = materialMetrics.fullMaterialScans;

        const auto submitStart = std::chrono::steady_clock::now();
        graphics.renderFrame(dt,
                             submittedRenderList,
                             submittedMaterialFrameData,
                             renderPipeline->getLatestSnapshot().objectUploads,
                             renderPipeline->getLatestSnapshot().cameraUploads,
                             submittedParticleData,
                             sceneViewport,
                             *uiBuffer,
                             editorPreview != nullptr && editorPreview->enabled ? *editorPreview : emptyEditorPreview,
                             stats,
                             passVisibility.renderScene && (frameBuildMode == FrameBuildMode::FullWorld ||
                                 frameBuildMode == FrameBuildMode::CachedWorldFrame)
                                 ? modelFrame : GtsModelFrameData{});
        if (pendingGraphicsRequest)
        {
            const auto observed = graphics.getGraphicsRuntimeState();
            if (!observed.pending)
            {
                pendingGraphicsRequest->publish(GraphicsSettingsRequestStatus::Applied, {}, observed);
                pendingGraphicsRequest.reset();
            }
        }
        const auto submitEnd    = std::chrono::steady_clock::now();
        GtsFrameStats finalStats = graphics.getLastFrameStats();
        if (finalStats.frameIndex != stats.frameIndex)
            finalStats = stats;
        finalStats.renderSubmitCpuMs =
            std::chrono::duration<float, std::milli>(submitEnd - submitStart).count();

        if (sceneFrameStats != nullptr)
            sceneFrameStats->onFrameStats(finalStats);
        profiler.add(finalStats, dt);
        if (profiler.shouldPrint())
        {
            printProfile(profiler);
            world.printSimulationProfiles();
            world.printControllerProfiles();
            world.resetSimulationProfiles();
            world.resetControllerProfiles();
            profiler.reset();
        }
    }
}
