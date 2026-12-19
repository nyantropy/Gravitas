#include "RenderGpuSystem.h"

RenderGpuSystem::Metrics RenderGpuSystem::getLastMetrics()
{
    return lastMetricsStorage();
}

void RenderGpuSystem::setDetailedMetricsEnabled(bool enabled)
{
    detailedMetricsEnabled = enabled;
}

void RenderGpuSystem::update(const EcsControllerContext& ctx)
{
    const auto startTime = std::chrono::steady_clock::now();
    const bool detailed  = detailedMetricsEnabled;
    Metrics    metrics;

    const auto discoveryStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
    const gts::rendering::RenderTransformSyncQueueStats queueStats =
        gts::rendering::takeRenderTransformSyncQueueStats(ctx.world);
    std::vector<EntityId> pending = gts::rendering::takeRenderTransformSyncs(ctx.world);
    if (detailed)
    {
        const auto discoveryEnd = std::chrono::steady_clock::now();
        metrics.candidateDiscoveryCpuMs =
            std::chrono::duration<float, std::milli>(discoveryEnd - discoveryStart).count();
    }

    metrics.queuedTransformDirty    = queueStats.queueAttempts;
    metrics.queuedRenderables       = static_cast<uint32_t>(pending.size());
    metrics.queuedEntriesDrained    = static_cast<uint32_t>(pending.size());
    metrics.duplicateQueueAttempts  = queueStats.queueDeduplications;
    metrics.queueDeduplications     = queueStats.queueDeduplications;
    metrics.processedTransformDirty = metrics.queuedEntriesDrained;

    const auto gatherStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
    {
        syncItems.clear();
        syncItems.reserve(pending.size());

        const bool detailed = detailedMetricsEnabled;
        for (EntityId entityId : pending)
        {
            Entity entity{entityId};

            const auto validationStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            metrics.ecsLookupsDuringGather += 3;
            const bool hasRequiredComponents = ctx.world.hasComponent<WorldTransformComponent>(entity) &&
                                               ctx.world.hasComponent<RenderGpuComponent>(entity) &&
                                               ctx.world.hasComponent<RenderDirtyComponent>(entity);
            if (detailed)
            {
                const auto validationEnd = std::chrono::steady_clock::now();
                metrics.validationCpuMs +=
                    std::chrono::duration<float, std::milli>(validationEnd - validationStart).count();
            }

            if (!hasRequiredComponents)
            {
                metrics.missingComponentEntriesSkipped += 1;
                metrics.staleQueueEntriesSkipped += 1;
                continue;
            }

            WorldTransformComponent& worldTransform = ctx.world.getComponent<WorldTransformComponent>(entity);
            RenderGpuComponent&      renderGpu      = ctx.world.getComponent<RenderGpuComponent>(entity);

            metrics.totalRenderables += 1;
            if (renderGpu.objectSSBOSlot == RENDERABLE_SLOT_UNALLOCATED)
            {
                metrics.skippedUnallocatedSlots += 1;
                metrics.objectSlotLookupFailures += 1;
                metrics.staleQueueEntriesSkipped += 1;
                continue;
            }

            const auto versionStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            const bool versionAlreadyUploaded =
                renderGpu.readyToRender && renderGpu.uploadedWorldTransformVersion == worldTransform.version;
            if (detailed)
            {
                const auto versionEnd = std::chrono::steady_clock::now();
                metrics.versionCheckCpuMs +=
                    std::chrono::duration<float, std::milli>(versionEnd - versionStart).count();
            }

            if (versionAlreadyUploaded)
            {
                metrics.readyVersionMatches += 1;
                metrics.unchangedVersionsSkipped += 1;
                continue;
            }

            syncItems.push_back({entity, worldTransform.version, renderGpu.objectSSBOSlot, worldTransform.matrix});
        }

        metrics.syncWorkItems = static_cast<uint32_t>(syncItems.size());
    }
    if (detailed)
    {
        const auto gatherEnd     = std::chrono::steady_clock::now();
        metrics.inputGatherCpuMs = std::chrono::duration<float, std::milli>(gatherEnd - gatherStart).count();
    }

    const auto processStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
    {
        batchRanges.clear();

        for (size_t begin = 0; begin < syncItems.size(); begin += TargetBatchSize)
        {
            const size_t end = std::min(begin + TargetBatchSize, syncItems.size());
            batchRanges.push_back({static_cast<uint32_t>(begin), static_cast<uint32_t>(end)});
            metrics.syncMaxBatchSize = std::max(metrics.syncMaxBatchSize, static_cast<uint32_t>(end - begin));
        }

        metrics.syncBatches = static_cast<uint32_t>(batchRanges.size());
        metrics.syncAverageBatchSize =
            metrics.syncBatches == 0 ? 0.0f
                                     : static_cast<float>(syncItems.size()) / static_cast<float>(metrics.syncBatches);
    }
    {
        batchOutput.stateUpdates.clear();
        batchOutput.snapshotInvalidations.clear();
        batchOutput.stateUpdates.reserve(syncItems.size());
        batchOutput.snapshotInvalidations.reserve(syncItems.size());

        for (const BatchRange& range : batchRanges)
        {
            for (uint32_t index = range.begin; index < range.end; ++index)
            {
                const RenderTransformSyncItem& item = syncItems[index];
                batchOutput.stateUpdates.push_back({item.entity, item.worldVersion, item.modelMatrix});
                batchOutput.snapshotInvalidations.push_back(item.entity);
            }
        }
    }
    if (detailed)
    {
        const auto processEnd        = std::chrono::steady_clock::now();
        metrics.batchProcessingCpuMs = std::chrono::duration<float, std::milli>(processEnd - processStart).count();
    }

    const auto mergeStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
    {
        const bool   detailed    = detailedMetricsEnabled;
        const size_t updateCount = batchOutput.stateUpdates.size();
        for (size_t index = 0; index < updateCount; ++index)
        {
            const RenderStateUpdate& update = batchOutput.stateUpdates[index];

            metrics.ecsLookupsDuringPublish += 2;
            if (!ctx.world.hasComponent<RenderGpuComponent>(update.entity) ||
                !ctx.world.hasComponent<RenderDirtyComponent>(update.entity))
            {
                metrics.staleQueueEntriesSkipped += 1;
                continue;
            }

            RenderGpuComponent&   renderGpu = ctx.world.getComponent<RenderGpuComponent>(update.entity);
            RenderDirtyComponent& dirty     = ctx.world.getComponent<RenderDirtyComponent>(update.entity);

            const auto copyStart                    = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            renderGpu.modelMatrix                   = update.modelMatrix;
            renderGpu.uploadedWorldTransformVersion = update.worldVersion;
            renderGpu.readyToRender                 = true;
            metrics.modelMatricesCopied += 1;
            if (detailed)
            {
                const auto copyEnd = std::chrono::steady_clock::now();
                metrics.matrixCopyCpuMs += std::chrono::duration<float, std::milli>(copyEnd - copyStart).count();
            }

            const auto uploadStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            dirty.transformDirty   = true;
            metrics.objectUploadRequests += 1;
            if (detailed)
            {
                const auto uploadEnd = std::chrono::steady_clock::now();
                metrics.objectUploadEnqueueCpuMs +=
                    std::chrono::duration<float, std::milli>(uploadEnd - uploadStart).count();
            }

            const auto invalidationStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            gts::rendering::queueRenderSnapshotDirty(ctx.world, batchOutput.snapshotInvalidations[index]);
            metrics.snapshotDirtyEnqueues += 1;
            metrics.syncSnapshotInvalidations += 1;
            if (detailed)
            {
                const auto invalidationEnd = std::chrono::steady_clock::now();
                metrics.snapshotInvalidationCpuMs +=
                    std::chrono::duration<float, std::milli>(invalidationEnd - invalidationStart).count();
            }

            metrics.updatedRenderables += 1;
            metrics.changedTransformsSynchronized += 1;
            metrics.syncStateUpdates += 1;
        }
    }
    if (detailed)
    {
        const auto mergeEnd      = std::chrono::steady_clock::now();
        metrics.outputMergeCpuMs = std::chrono::duration<float, std::milli>(mergeEnd - mergeStart).count();
    }

    const auto cleanupStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
    pending.clear();
    if (detailed)
    {
        const auto cleanupEnd     = std::chrono::steady_clock::now();
        metrics.queueCleanupCpuMs = std::chrono::duration<float, std::milli>(cleanupEnd - cleanupStart).count();
    }

    metrics.scanAndCompareCpuMs = metrics.candidateDiscoveryCpuMs + metrics.inputGatherCpuMs + metrics.validationCpuMs +
                                  metrics.versionCheckCpuMs;
    metrics.modelSyncCpuMs      = metrics.batchProcessingCpuMs + metrics.outputMergeCpuMs + metrics.matrixCopyCpuMs +
                                  metrics.objectUploadEnqueueCpuMs + metrics.snapshotInvalidationCpuMs;
    metrics.cpuTimeMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - startTime).count();
    lastMetricsStorage() = metrics;
}

RenderGpuSystem::Metrics& RenderGpuSystem::lastMetricsStorage()
{
    static Metrics metrics{};
    return metrics;
}

bool RenderGpuSystem::detailedMetricsEnabled = false;
