#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>

#include "ECSControllerSystem.h"
#include "GeometryBindingLifecycle.h"
#include "RenderDirtyComponent.h"
#include "RenderGpuComponent.h"
#include "WorldTransformComponent.h"

// Controller system that keeps render GPU object data synchronized with resolved
// scene state. TransformSystem owns hierarchy traversal and writes
// WorldTransformComponent; rendering consumes its versioned matrix through the
// scene-local render-transform sync queue.
class RenderGpuSystem : public ECSControllerSystem
{
    public:
    struct Metrics
    {
        uint32_t totalRenderables               = 0;
        uint32_t updatedRenderables             = 0;
        uint32_t skippedUnallocatedSlots        = 0;
        uint32_t readyVersionMatches            = 0;
        uint32_t snapshotDirtyEnqueues          = 0;
        uint32_t queuedTransformDirty           = 0;
        uint32_t processedTransformDirty        = 0;
        uint32_t fullScanRenderablesVisited     = 0;
        uint32_t queuedRenderables              = 0;
        uint32_t queuedEntriesDrained           = 0;
        uint32_t staleQueueEntriesSkipped       = 0;
        uint32_t missingComponentEntriesSkipped = 0;
        uint32_t unchangedVersionsSkipped       = 0;
        uint32_t changedTransformsSynchronized  = 0;
        uint32_t modelMatricesCopied            = 0;
        uint32_t objectUploadRequests           = 0;
        uint32_t duplicateQueueAttempts         = 0;
        uint32_t queueDeduplications            = 0;
        uint32_t objectSlotLookupFailures       = 0;
        uint32_t syncWorkItems                  = 0;
        uint32_t syncBatches                    = 0;
        uint32_t syncMaxBatchSize               = 0;
        uint32_t syncStateUpdates               = 0;
        uint32_t syncSnapshotInvalidations      = 0;
        uint32_t ecsLookupsDuringGather         = 0;
        uint32_t ecsLookupsDuringPublish        = 0;
        float    syncAverageBatchSize           = 0.0f;
        float    cpuTimeMs                      = 0.0f;
        float    scanAndCompareCpuMs            = 0.0f;
        float    modelSyncCpuMs                 = 0.0f;
        float    candidateDiscoveryCpuMs        = 0.0f;
        float    inputGatherCpuMs               = 0.0f;
        float    validationCpuMs                = 0.0f;
        float    versionCheckCpuMs              = 0.0f;
        float    batchProcessingCpuMs           = 0.0f;
        float    outputMergeCpuMs               = 0.0f;
        float    matrixCopyCpuMs                = 0.0f;
        float    objectUploadEnqueueCpuMs       = 0.0f;
        float    snapshotInvalidationCpuMs      = 0.0f;
        float    queueCleanupCpuMs              = 0.0f;
    };

    static Metrics getLastMetrics();

    static void setDetailedMetricsEnabled(bool enabled);

    void update(const EcsControllerContext& ctx) override;

    private:
    using TimePoint                           = std::chrono::steady_clock::time_point;
    static constexpr uint32_t TargetBatchSize = 1024;

    struct RenderTransformSyncItem
    {
        Entity       entity       = INVALID_ENTITY;
        uint32_t     worldVersion = 0;
        ssbo_id_type objectSlot   = RENDERABLE_SLOT_UNALLOCATED;
        glm::mat4    modelMatrix  = glm::mat4(1.0f);
    };

    struct RenderStateUpdate
    {
        Entity    entity       = INVALID_ENTITY;
        uint32_t  worldVersion = 0;
        glm::mat4 modelMatrix  = glm::mat4(1.0f);
    };

    struct BatchRange
    {
        uint32_t begin = 0;
        uint32_t end   = 0;
    };

    struct RenderSyncBatchOutput
    {
        std::vector<RenderStateUpdate> stateUpdates;
        std::vector<Entity>            snapshotInvalidations;
    };

    std::vector<RenderTransformSyncItem> syncItems;
    std::vector<BatchRange>              batchRanges;
    RenderSyncBatchOutput                batchOutput;

    static Metrics& lastMetricsStorage();

    static bool detailedMetricsEnabled;
};
