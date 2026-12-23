#include "RenderingRuntime.h"
#include "RenderingControllerContext.h"

#include <algorithm>
#include <chrono>
#include <vector>

#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "GtsFrameStats.h"
#include "GtsModelFrameData.h"
#include "GtsScene.h"
#include "ISceneFrameStats.h"
#include "IGtsGraphicsModule.h"
#include "MaterialBindingSystem.h"
#include "ParticleFrameData.h"
#include "ProfileAccumulator.h"
#include "DynamicMeshBindingSystem.h"
#include "GraphicsSettingsRequestCompletion.h"
#include "RenderCommandExtractor.h"
#include "RenderExtractionSnapshot.h"
#include "RenderExtractionSnapshotBuilder.h"
#include "RenderGpuSystem.h"
#include "RenderPassVisibilityComponent.h"
#include "RenderPipeline.h"
#include "RenderViewportRequestComponent.h"
#include "TimeContext.h"
#include "TransformSystem.h"
#include "UiCommand.h"
#include "UiSystem.h"
#include "UiSurfaceMetrics.h"

namespace gts::rendering
{
    bool RenderingRuntime::prepareViewport(EcsControllerContext& ctx)
    {
        auto&       rendering  = controllerContext(ctx);
        const auto& window     = rendering.window;
        auto        requested  = window;
        viewports.sceneVisible = true;
        if (ctx.world.hasAny<RenderViewportRequestComponent>())
        {
            const auto& viewport = ctx.world.getSingleton<RenderViewportRequestComponent>();
            if (viewport.bounds.valid())
                requested = viewport.bounds.clampedTo(window.width, window.height);
            viewports.sceneVisible = viewport.sceneVisible;
        }

        viewports.constrained    = requested != window;
        viewports.outputViewport = graphics.sceneOutputViewport(requested, window.width, window.height);
        rendering.sceneViewport  = viewports.outputViewport;

        const auto  surface = uiSystem->getDefaultSurface();
        const auto& current = uiSystem->findSurface(surface)->desc();
        const auto  bounds  = UiSurfaceMetrics(window.width, window.height).fromPixels(viewports.outputViewport);
        if (current.rect != bounds || current.visible != viewports.sceneVisible ||
            current.kind != UiSurfaceKind::Viewport)
        {
            auto desc    = current;
            desc.kind    = UiSurfaceKind::Viewport;
            desc.rect    = bounds;
            desc.visible = viewports.sceneVisible;
            uiSystem->setSurfaceDesc(surface, desc);
        }
        return viewports.sceneVisible;
    }

    void RenderingRuntime::renderFrame(float                     dt,
                                       GtsScene&                 activeScene,
                                       const TimeContext&        time,
                                       uint32_t                  simulationTickCount,
                                       float                     simulationCpuMs,
                                       float                     controllerCpuMs,
                                       float                     frameCpuMs,
                                       uint32_t                  extraControllerSystemCount,
                                       const RenderViewportRect& window,
                                       ProfileAccumulator&       profiler)
    {
        ECSWorld&                world          = activeScene.getWorld();
        const FrameBuildMode     frameBuildMode = frameBuildModeSelector(world.getCurrentExecutionSelection());
        const bool               buildWorld     = viewports.sceneVisible && frameBuildMode == FrameBuildMode::FullWorld;
        const bool               hasWorldFrame =
            buildWorld || (viewports.sceneVisible && frameBuildMode == FrameBuildMode::CachedWorldFrame);

        GtsFrameStats stats;
        stats.fps         = (dt > 0.0f) ? 1.0f / dt : 0.0f;
        stats.frameTimeMs = dt * 1000.0f;
        if (hasWorldFrame)
        {
            stats.visibleObjects = static_cast<uint32_t>(renderPipeline->getExtractor().getLastVisibleRenderables());
            stats.totalObjects   = static_cast<uint32_t>(renderPipeline->getExtractor().getLastTotalRenderables());
        }
        stats.controllerSystemCount =
            static_cast<uint32_t>(world.getControllerSystemCount()) + extraControllerSystemCount;
        stats.simulationSystemCount                  = static_cast<uint32_t>(world.getSimulationSystemCount());
        const auto renderMetrics                     = RenderGpuSystem::getLastMetrics();
        const auto transformMetrics                  = gts::transform::TransformSystem::getLastMetrics();
        const auto dynamicMeshMetrics                = DynamicMeshBindingSystem::getLastMetrics();
        stats.renderGpuUpdatedCount                  = renderMetrics.updatedRenderables;
        stats.renderGpuTotalCount                    = renderMetrics.totalRenderables;
        stats.renderGpuVersionMatchCount             = renderMetrics.readyVersionMatches;
        stats.renderGpuUnallocatedSlotCount          = renderMetrics.skippedUnallocatedSlots;
        stats.renderGpuSnapshotDirtyEnqueueCount     = renderMetrics.snapshotDirtyEnqueues;
        stats.renderGpuFullScanVisitedCount          = renderMetrics.fullScanRenderablesVisited;
        stats.renderGpuQueuedCount                   = renderMetrics.queuedRenderables;
        stats.renderGpuQueueDrainedCount             = renderMetrics.queuedEntriesDrained;
        stats.renderGpuStaleSkippedCount             = renderMetrics.staleQueueEntriesSkipped;
        stats.renderGpuMissingComponentSkippedCount  = renderMetrics.missingComponentEntriesSkipped;
        stats.renderGpuUnchangedSkippedCount         = renderMetrics.unchangedVersionsSkipped;
        stats.renderGpuChangedSyncCount              = renderMetrics.changedTransformsSynchronized;
        stats.renderGpuMatrixCopyCount               = renderMetrics.modelMatricesCopied;
        stats.renderGpuObjectUploadRequestCount      = renderMetrics.objectUploadRequests;
        stats.renderGpuDuplicateQueueAttemptCount    = renderMetrics.duplicateQueueAttempts;
        stats.renderGpuQueueDeduplicationCount       = renderMetrics.queueDeduplications;
        stats.renderGpuObjectSlotLookupFailureCount  = renderMetrics.objectSlotLookupFailures;
        stats.renderGpuSyncWorkItemCount             = renderMetrics.syncWorkItems;
        stats.renderGpuSyncBatchCount                = renderMetrics.syncBatches;
        stats.renderGpuSyncMaxBatchSize              = renderMetrics.syncMaxBatchSize;
        stats.renderGpuSyncAverageBatchSize          = renderMetrics.syncAverageBatchSize;
        stats.renderGpuSyncStateUpdateCount          = renderMetrics.syncStateUpdates;
        stats.renderGpuSyncSnapshotInvalidationCount = renderMetrics.syncSnapshotInvalidations;
        stats.renderGpuEcsLookupGatherCount          = renderMetrics.ecsLookupsDuringGather;
        stats.renderGpuEcsLookupPublishCount         = renderMetrics.ecsLookupsDuringPublish;
        stats.renderGpuCpuMs                         = renderMetrics.cpuTimeMs;
        stats.renderGpuScanCompareCpuMs              = renderMetrics.scanAndCompareCpuMs;
        stats.renderGpuModelSyncCpuMs                = renderMetrics.modelSyncCpuMs;
        stats.renderGpuCandidateDiscoveryCpuMs       = renderMetrics.candidateDiscoveryCpuMs;
        stats.renderGpuInputGatherCpuMs              = renderMetrics.inputGatherCpuMs;
        stats.renderGpuValidationCpuMs               = renderMetrics.validationCpuMs;
        stats.renderGpuVersionCheckCpuMs             = renderMetrics.versionCheckCpuMs;
        stats.renderGpuBatchProcessingCpuMs          = renderMetrics.batchProcessingCpuMs;
        stats.renderGpuOutputMergeCpuMs              = renderMetrics.outputMergeCpuMs;
        stats.renderGpuMatrixCopyCpuMs               = renderMetrics.matrixCopyCpuMs;
        stats.renderGpuObjectUploadEnqueueCpuMs      = renderMetrics.objectUploadEnqueueCpuMs;
        stats.renderGpuSnapshotInvalidationCpuMs     = renderMetrics.snapshotInvalidationCpuMs;
        stats.renderGpuQueueCleanupCpuMs             = renderMetrics.queueCleanupCpuMs;
        stats.dynamicMeshQueuedCount                 = dynamicMeshMetrics.queuedMeshes;
        stats.dynamicMeshCandidateCount              = dynamicMeshMetrics.candidateEntities;
        stats.dynamicMeshUnchangedSkippedCount       = dynamicMeshMetrics.unchangedMeshesSkipped;
        stats.dynamicMeshFailedVersionSkippedCount   = dynamicMeshMetrics.failedVersionsSkipped;
        stats.dynamicMeshChangedCount                = dynamicMeshMetrics.changedMeshesProcessed;
        stats.dynamicMeshInvalidCount                = dynamicMeshMetrics.invalidMeshes;
        stats.dynamicMeshGpuAllocationCount          = dynamicMeshMetrics.gpuMeshAllocations;
        stats.dynamicMeshGpuReallocationCount        = dynamicMeshMetrics.gpuMeshReallocations;
        stats.dynamicMeshInPlaceUpdateCount          = dynamicMeshMetrics.inPlaceGpuUpdates;
        stats.dynamicMeshResourceRecreatedCount      = dynamicMeshMetrics.meshResourcesRecreated;
        stats.dynamicMeshInvalidationCount           = dynamicMeshMetrics.renderablesInvalidated;
        stats.dynamicMeshBoundsRecomputedCount       = dynamicMeshMetrics.boundsRecomputed;
        stats.dynamicMeshNormalsGeneratedCount       = dynamicMeshMetrics.normalsGenerated;
        stats.dynamicMeshTangentsGeneratedCount      = dynamicMeshMetrics.tangentsGenerated;
        stats.dynamicMeshVerticesProcessed           = dynamicMeshMetrics.verticesProcessed;
        stats.dynamicMeshIndicesProcessed            = dynamicMeshMetrics.indicesProcessed;
        stats.dynamicMeshCpuBytesCopied              = dynamicMeshMetrics.cpuBytesCopied;
        stats.dynamicMeshVertexBytesUploaded         = dynamicMeshMetrics.vertexBytesUploaded;
        stats.dynamicMeshIndexBytesUploaded          = dynamicMeshMetrics.indexBytesUploaded;
        stats.dynamicMeshVertexBytesAllocated        = dynamicMeshMetrics.vertexBytesAllocated;
        stats.dynamicMeshIndexBytesAllocated         = dynamicMeshMetrics.indexBytesAllocated;
        stats.dynamicMeshCandidateDiscoveryCpuMs     = dynamicMeshMetrics.candidateDiscoveryCpuMs;
        stats.dynamicMeshVersionCheckCpuMs           = dynamicMeshMetrics.versionCheckCpuMs;
        stats.dynamicMeshValidationCpuMs             = dynamicMeshMetrics.validationCpuMs;
        stats.dynamicMeshBoundsCpuMs                 = dynamicMeshMetrics.boundsCpuMs;
        stats.dynamicMeshGeometryPreparationCpuMs    = dynamicMeshMetrics.geometryPreparationCpuMs;
        stats.dynamicMeshTemporaryCopyCpuMs          = dynamicMeshMetrics.temporaryCopyCpuMs;
        stats.dynamicMeshResourceAllocationCpuMs     = dynamicMeshMetrics.resourceAllocationCpuMs;
        stats.dynamicMeshVertexUploadCpuMs           = dynamicMeshMetrics.vertexUploadCpuMs;
        stats.dynamicMeshIndexUploadCpuMs            = dynamicMeshMetrics.indexUploadCpuMs;
        stats.dynamicMeshPublicationCpuMs            = dynamicMeshMetrics.publicationCpuMs;
        stats.dynamicMeshInvalidationCpuMs           = dynamicMeshMetrics.invalidationCpuMs;
        stats.dynamicMeshCleanupCpuMs                = dynamicMeshMetrics.cleanupCpuMs;
        stats.transformQueuedCount                   = transformMetrics.queuedTransforms;
        stats.transformProcessedCount                = transformMetrics.processedTransforms;
        stats.transformUpdatedCount                  = transformMetrics.updatedWorldTransforms;
        stats.transformChangedRootCount              = transformMetrics.changedRoots;
        stats.transformWorkItemCount                 = transformMetrics.workItems;
        stats.transformBatchCount                    = transformMetrics.batches;
        stats.transformHierarchyLevelCount           = transformMetrics.hierarchyLevels;
        stats.transformMaxBatchSize                  = transformMetrics.maxBatchSize;
        stats.transformDuplicateWorkRemovedCount     = transformMetrics.duplicateWorkRemoved;
        stats.transformAverageBatchSize              = transformMetrics.averageBatchSize;
        stats.transformResolveCpuMs                  = transformMetrics.cpuTimeMs;
        stats.transformWorkCollectionCpuMs           = transformMetrics.workCollectionCpuMs;
        stats.transformHierarchySchedulingCpuMs      = transformMetrics.hierarchySchedulingCpuMs;
        stats.transformInputGatherCpuMs              = transformMetrics.inputGatherCpuMs;
        stats.transformMatrixCalculationCpuMs        = transformMetrics.matrixCalculationCpuMs;
        stats.transformChangedListEmissionCpuMs      = transformMetrics.changedListEmissionCpuMs;
        stats.transformQueueChildrenCpuMs            = transformMetrics.queueChildrenCpuMs;
        stats.transformResolveWorldCpuMs             = transformMetrics.resolveWorldCpuMs;
        stats.transformPublishWorldCpuMs             = transformMetrics.publishWorldCpuMs;
        stats.simulationTickCount                    = simulationTickCount;
        stats.simulationCpuMs                        = simulationCpuMs;
        stats.controllerCpuMs                        = controllerCpuMs;
        stats.frameCpuMs                             = frameCpuMs;
        stats.frameIndex                             = time.frame;
        auto* sceneFrameStats                        = dynamic_cast<ISceneFrameStats*>(&activeScene);
        if (sceneFrameStats != nullptr)
            sceneFrameStats->populateFrameStats(stats);

        static const RenderExtractionSnapshot   emptySnapshot;
        static const GtsModelFrameData          emptyModelFrame;
        static const std::vector<RenderCommand> emptyRenderList;
        if (buildWorld)
        {
            renderPipeline->build(world);
            modelFrame = renderPipeline->extractModels(world, resources());
        }

        static const UiCommandBuffer         emptyUiBuffer;
        const UiCommandBuffer*               uiBuffer = &emptyUiBuffer;
        static const EditorPreviewRenderData emptyEditorPreview;
        EditorPreviewRenderData*             editorPreview = nullptr;
        if (world.hasAny<EditorPreviewRenderComponent>())
        {
            editorPreview = &world.getSingleton<EditorPreviewRenderComponent>().data;
            if (editorPreview->enabled)
            {
                const auto& viewport          = editorPreview->viewport;
                editorPreview->colorTextureID = graphics.ensureEditorPreviewTarget(viewport.width, viewport.height);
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
            uiBuffer = &uiSystem->extractCommandsRef(window.width, window.height);
        }
        else
        {
            uiSystem->setEnabled(false);
        }

        const ParticleFrameData  emptyParticleData;
        const ParticleFrameData& particleData = world.hasAny<ParticleFrameDataComponent>()
                                                    ? world.getSingleton<ParticleFrameDataComponent>().frameData
                                                    : emptyParticleData;
        const RenderPassVisibilityComponent passVisibility = world.hasAny<RenderPassVisibilityComponent>()
                                                                 ? world.getSingleton<RenderPassVisibilityComponent>()
                                                                 : RenderPassVisibilityComponent::allVisible();

        const bool  submitScene = hasWorldFrame && passVisibility.renderScene;
        const auto& snapshot    = hasWorldFrame ? renderPipeline->getLatestSnapshot() : emptySnapshot;
        const auto& submittedRenderList =
            submitScene ? renderPipeline->getExtractor().getLastCommands() : emptyRenderList;
        const ParticleFrameData& submittedParticleData =
            passVisibility.renderParticles && buildWorld ? particleData : emptyParticleData;

        const auto pipelineMetrics =
            buildWorld ? renderPipeline->getLastPipelineMetrics() : RenderPipeline::PipelineMetrics{};
        const auto extractorMetrics =
            submitScene ? renderPipeline->getExtractor().getLastMetrics() : RenderCommandExtractor::Metrics{};
        const auto snapMetrics = buildWorld ? renderPipeline->getSnapshotBuilder().getLastMetrics()
                                            : RenderExtractionSnapshotBuilder::Metrics{};
        const auto uiMetrics   = uiSystem->getLastMetrics();

        stats.snapshotBuildCpuMs     = pipelineMetrics.snapshotBuildCpuMs;
        stats.visibilityCpuMs        = pipelineMetrics.visibilityCpuMs;
        stats.renderExtractCpuMs     = extractorMetrics.extractCpuMs;
        stats.renderExtractSortCpuMs = extractorMetrics.sortCpuMs;

        stats.snapshotStaticCount              = snapMetrics.staticRenderableCount;
        stats.snapshotDynamicCount             = snapMetrics.dynamicRenderableCount;
        stats.snapshotDirtyCount               = snapMetrics.dirtyUpdatedCount;
        stats.snapshotReusedCount              = snapMetrics.reusedCount;
        stats.snapshotUpdateWorkItemCount      = snapMetrics.updateWorkItems;
        stats.snapshotUpdateBatchCount         = snapMetrics.updateBatches;
        stats.snapshotRefreshedEntryCount      = snapMetrics.refreshedEntries;
        stats.snapshotFullRebuildCount         = snapMetrics.fullRebuilds;
        stats.snapshotStorageReallocationCount = snapMetrics.storageReallocations;
        stats.snapshotMaxBatchSize             = snapMetrics.maxBatchSize;
        stats.snapshotAverageBatchSize         = snapMetrics.averageBatchSize;
        stats.snapshotDirtyCollectionCpuMs     = snapMetrics.dirtyCollectionCpuMs;
        stats.snapshotInputGatherCpuMs         = snapMetrics.inputGatherCpuMs;
        stats.snapshotEntryRefreshCpuMs        = snapMetrics.entryRefreshCpuMs;
        stats.snapshotAggregateMergeCpuMs      = snapMetrics.aggregateMergeCpuMs;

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

        stats.totalObjects                      = extractorMetrics.totalRenderables;
        stats.visibleObjects                    = extractorMetrics.visibleRenderables;
        stats.renderCommandVisitedCount         = extractorMetrics.visitedRenderables;
        stats.renderCommandTotalCount           = extractorMetrics.cachedCommands;
        stats.renderCommandUpdatedCount         = extractorMetrics.updatedCommands;
        stats.renderCommandSortedCount          = extractorMetrics.sortedThisFrame ? 1u : 0u;
        const auto materialMetrics              = MaterialBindingSystem::getLastMetrics();
        stats.materialQueuedCount               = materialMetrics.queuedMaterials;
        stats.materialSynchronizedCount         = materialMetrics.synchronizedMaterials;
        stats.materialUserInvalidationCount     = materialMetrics.userInvalidations;
        stats.materialFallbackSubstitutionCount = materialMetrics.fallbackSubstitutions;
        stats.materialReferenceAddCount         = materialMetrics.referenceAdds;
        stats.materialReferenceRemoveCount      = materialMetrics.referenceRemoves;
        stats.materialFullScanCount             = materialMetrics.fullMaterialScans;

        const auto submitStart = std::chrono::steady_clock::now();
        graphics.renderFrame(dt,
                             submittedRenderList,
                             submitScene ? snapshot.materialFrameData : emptySnapshot.materialFrameData,
                             snapshot.objectUploads,
                             snapshot.cameraUploads,
                             submittedParticleData,
                             viewports,
                             *uiBuffer,
                             editorPreview != nullptr && editorPreview->enabled ? *editorPreview : emptyEditorPreview,
                             stats,
                             submitScene ? modelFrame : emptyModelFrame);
        if (pendingGraphicsRequest)
        {
            const auto observed = graphics.getGraphicsRuntimeState();
            if (!observed.pending)
            {
                pendingGraphicsRequest->publish(GraphicsSettingsRequestStatus::Applied, {}, observed);
                pendingGraphicsRequest.reset();
            }
        }
        const auto    submitEnd  = std::chrono::steady_clock::now();
        GtsFrameStats finalStats = graphics.getLastFrameStats();
        if (finalStats.frameIndex != stats.frameIndex)
            finalStats = stats;
        finalStats.renderSubmitCpuMs = std::chrono::duration<float, std::milli>(submitEnd - submitStart).count();

        if (sceneFrameStats != nullptr)
            sceneFrameStats->onFrameStats(finalStats);
        profiler.add(finalStats, dt);
        if (profiler.shouldPrint())
        {
            profiler.printProfile();
            world.printSimulationProfiles();
            world.printControllerProfiles();
            world.resetSimulationProfiles();
            world.resetControllerProfiles();
            profiler.reset();
        }
    }
} // namespace gts::rendering
