#include "DynamicMeshBindingSystem.h"

void DynamicMeshBindingSystem::setDetailedMetricsEnabled(bool enabled)
{
    detailedMetricsEnabled = enabled;
}

DynamicMeshBindingSystem::Metrics DynamicMeshBindingSystem::getLastMetrics()
{
    return lastMetricsStorage();
}

void DynamicMeshBindingSystem::update(const EcsControllerContext& ctx)
{
    const auto systemStart = std::chrono::steady_clock::now();
    Metrics    metrics;

    const auto discoveryStart = std::chrono::steady_clock::now();
    auto       pendingMeshes  = gts::rendering::takeDynamicMeshRefreshes(ctx.world);
    metrics.candidateDiscoveryCpuMs =
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - discoveryStart).count();
    metrics.queuedMeshes = static_cast<uint32_t>(pendingMeshes.size());
    if (pendingMeshes.empty())
    {
        metrics.cpuTimeMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - systemStart).count();
        lastMetricsStorage() = metrics;
        return;
    }

    auto& commands = ctx.world.commands();
    if (gts::rendering::controllerContext(ctx).resources != nullptr)
    {
        gts::rendering::controllerContext(ctx).resources->takeProceduralMeshUploadMetrics();
        gts::rendering::controllerContext(ctx).resources->beginProceduralMeshUpdateBatch(metrics.queuedMeshes);
    }

    for (EntityId entityId : pendingMeshes)
    {
        metrics.candidateEntities += 1;
        Entity entity{entityId};
        if (!ctx.world.hasComponent<DynamicMeshComponent>(entity))
        {
            metrics.missingComponents += 1;
            continue;
        }

        const gts::rendering::DynamicMeshSyncResult result = gts::rendering::syncDynamicMeshBinding(
            ctx.world, entity, gts::rendering::controllerContext(ctx).resources, commands);
        metrics.versionCheckCpuMs += result.versionCheckCpuMs;
        metrics.validationCpuMs += result.validationCpuMs;
        metrics.boundsCpuMs += result.boundsCpuMs;
        metrics.resourceUploadCpuMs += result.uploadCpuMs;
        metrics.publicationCpuMs += result.publicationCpuMs;
        metrics.invalidationCpuMs += result.invalidationCpuMs;
        metrics.cleanupCpuMs += result.cleanupCpuMs;
        if (result.skippedUnchanged)
            metrics.unchangedMeshesSkipped += 1;
        if (result.skippedFailedVersion)
            metrics.failedVersionsSkipped += 1;
        if (result.invalid)
            metrics.invalidMeshes += 1;
        if (result.processed)
        {
            metrics.changedMeshesProcessed += 1;
            metrics.verticesProcessed += result.vertexCount;
            metrics.indicesProcessed += result.indexCount;
            metrics.cpuBytesCopied += static_cast<uint64_t>(result.vertexBytes) + result.indexBytes;
            if (result.uploaded)
            {
                metrics.vertexBytesUploaded += result.vertexBytes;
                metrics.indexBytesUploaded += result.indexBytes;
            }
        }
        if (result.allocated)
            metrics.gpuMeshAllocations += 1;
        if (result.reallocated)
            metrics.gpuMeshReallocations += 1;
        if (result.inPlaceUpdate)
            metrics.inPlaceGpuUpdates += 1;
        if (result.renderableInvalidated)
            metrics.renderablesInvalidated += 1;
        if (result.boundsRecomputed)
            metrics.boundsRecomputed += 1;
    }

    if (gts::rendering::controllerContext(ctx).resources != nullptr)
    {
        gts::rendering::controllerContext(ctx).resources->endProceduralMeshUpdateBatch();
        const ProceduralMeshUploadMetrics uploads =
            gts::rendering::controllerContext(ctx).resources->takeProceduralMeshUploadMetrics();
        if (uploads.uploadCalls != 0)
        {
            metrics.gpuMeshAllocations       = uploads.gpuAllocations;
            metrics.gpuMeshReallocations     = uploads.gpuReallocations;
            metrics.inPlaceGpuUpdates        = uploads.inPlaceUpdates;
            metrics.meshResourcesRecreated   = uploads.meshResourcesRecreated;
            metrics.normalsGenerated         = uploads.generatedNormals;
            metrics.tangentsGenerated        = uploads.generatedTangents;
            metrics.vertexBytesUploaded      = uploads.vertexBytesUploaded;
            metrics.indexBytesUploaded       = uploads.indexBytesUploaded;
            metrics.vertexBytesAllocated     = uploads.vertexBytesAllocated;
            metrics.indexBytesAllocated      = uploads.indexBytesAllocated;
            metrics.geometryPreparationCpuMs = uploads.geometryPreparationCpuMs;
            metrics.temporaryCopyCpuMs       = uploads.temporaryCopyCpuMs;
            metrics.resourceAllocationCpuMs  = uploads.resourceAllocationCpuMs;
            metrics.vertexUploadCpuMs        = uploads.vertexUploadCpuMs;
            metrics.indexUploadCpuMs         = uploads.indexUploadCpuMs;
            metrics.cleanupCpuMs += uploads.cleanupCpuMs;
            if (uploads.cpuBytesCopied != 0)
                metrics.cpuBytesCopied = uploads.cpuBytesCopied;
        }
    }

    if (!detailedMetricsEnabled)
    {
        metrics.candidateDiscoveryCpuMs  = 0.0f;
        metrics.versionCheckCpuMs        = 0.0f;
        metrics.validationCpuMs          = 0.0f;
        metrics.geometryPreparationCpuMs = 0.0f;
        metrics.normalTangentCpuMs       = 0.0f;
        metrics.boundsCpuMs              = 0.0f;
        metrics.temporaryCopyCpuMs       = 0.0f;
        metrics.resourceAllocationCpuMs  = 0.0f;
        metrics.vertexUploadCpuMs        = 0.0f;
        metrics.indexUploadCpuMs         = 0.0f;
        metrics.resourceUploadCpuMs      = 0.0f;
        metrics.publicationCpuMs         = 0.0f;
        metrics.invalidationCpuMs        = 0.0f;
        metrics.cleanupCpuMs             = 0.0f;
    }

    metrics.cpuTimeMs =
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - systemStart).count();
    lastMetricsStorage() = metrics;
}

DynamicMeshBindingSystem::Metrics& DynamicMeshBindingSystem::lastMetricsStorage()
{
    static Metrics metrics{};
    return metrics;
}

bool DynamicMeshBindingSystem::detailedMetricsEnabled = false;
