#pragma once

#include "MaterialRuntimeAccess.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <unordered_map>
#include <utility>

#include "BoundsComponent.h"
#include "CameraGpuComponent.h"
#include "CullFlagsComponent.h"
#include "ECSWorld.h"
#include "FrustumCuller.h"
#include "GraphicsConstants.h"
#include "LightExtraction.h"
#include "MaterialReferenceComponent.h"
#include "MaterialRuntime.h"
#include "MeshGpuComponent.h"
#include "RenderDirtyComponent.h"
#include "RenderExtractionSnapshot.h"
#include "RenderGpuComponent.h"
#include "RenderCameraSelectionComponent.h"
#include "RenderInvalidationLifecycle.h"
#include "RenderStaticTag.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

class RenderExtractionSnapshotBuilder
{
    public:
    struct Metrics
    {
        float    buildCpuMs             = 0.0f;
        uint32_t renderableCount        = 0;
        uint32_t dirtyUpdatedCount      = 0;
        uint32_t reusedCount            = 0;
        uint32_t staticRenderableCount  = 0;
        uint32_t dynamicRenderableCount = 0;
        uint32_t staticUpdatedCount     = 0;
        uint32_t dynamicUpdatedCount    = 0;
        uint32_t dirtyEntries           = 0;
        uint32_t updateWorkItems        = 0;
        uint32_t updateBatches          = 0;
        uint32_t refreshedEntries       = 0;
        uint32_t fullRebuilds           = 0;
        uint32_t storageReallocations   = 0;
        uint32_t maxBatchSize           = 0;
        float    averageBatchSize       = 0.0f;
        float    dirtyCollectionCpuMs   = 0.0f;
        float    inputGatherCpuMs       = 0.0f;
        float    entryRefreshCpuMs      = 0.0f;
        float    aggregateMergeCpuMs    = 0.0f;
    };

    RenderExtractionSnapshotBuilder();

    ~RenderExtractionSnapshotBuilder();

    RenderExtractionSnapshotBuilder(const RenderExtractionSnapshotBuilder&)            = delete;
    RenderExtractionSnapshotBuilder& operator=(const RenderExtractionSnapshotBuilder&) = delete;

    RenderExtractionSnapshot& build(ECSWorld& world);

    Metrics getLastMetrics() const;

    const RenderExtractionSnapshot& getLatestSnapshot() const;

    void resetSceneState();

    static void notifyRenderableRemoved(ECSWorld& world, Entity entity, const RenderGpuComponent& renderGpu);

    private:
    struct SnapshotEntryMetadata
    {
        RenderableID id       = 0;
        bool         isStatic = false;
    };

    static constexpr uint32_t InvalidIndex    = std::numeric_limits<uint32_t>::max();
    static constexpr uint32_t TargetBatchSize = 1024;

    struct SnapshotUpdateItem
    {
        Entity                                     entity          = INVALID_ENTITY;
        RenderableID                               id              = 0;
        uint32_t                                   index           = InvalidIndex;
        ssbo_id_type                               objectSlot      = RENDERABLE_SLOT_UNALLOCATED;
        bool                                       inserted        = false;
        bool                                       isStatic        = false;
        bool                                       transformDirty  = false;
        bool                                       materialDirty   = false;
        bool                                       meshDirty       = false;
        bool                                       objectDataDirty = false;
        glm::mat4                                  modelMatrix     = glm::mat4(1.0f);
        glm::vec4                                  uvTransform     = {1.0f, 1.0f, 0.0f, 0.0f};
        mesh_id_type                               meshID          = 0;
        uint32_t                                   indexCount      = 0;
        MaterialInstanceHandle                     material;
        MaterialGpuHandle                          materialGpu;
        MaterialVariantKey                         variantKey{};
        RenderQueue                                renderQueue = RenderQueue::Opaque;
        std::vector<SubmeshMaterialRuntimeBinding> submeshMaterials;
    };

    struct SnapshotBatchRange
    {
        uint32_t begin = 0;
        uint32_t end   = 0;
    };

    RenderExtractionSnapshot snapshot;
    Metrics                  lastMetrics;
    // Persistent dense snapshot storage.
    // Indexing contract:
    //   - snapshot.renderables[i], snapshot.occupiedSlots[i], and entryMetadata[i]
    //     describe the same live renderable.
    //   - slotToIndex provides O(1) lookup from SSBO slot to dense index.
    //   - entityToIndex mirrors that lookup for removal safety during teardown.
    // Incremental update contract:
    //   - build() only rewrites entries for renderables whose RenderDirtyComponent
    //     flags are set or that do not yet exist in the persistent vectors.
    //   - removals are authoritative via the RenderGpuComponent removal callback,
    //     which swap-removes the dense entry and marks m_snapshotDirty.
    //   - m_snapshotDirty is raised on add/remove/update so downstream stages can
    //     skip command regeneration when the extraction snapshot is unchanged.
    //     UV-only uploads leave draw commands and per-object visibility intact.
    std::vector<SnapshotEntryMetadata>         entryMetadata;
    std::vector<SnapshotUpdateItem>            snapshotUpdateItems;
    std::vector<SnapshotBatchRange>            snapshotBatchRanges;
    std::vector<uint32_t>                      slotToIndex;
    std::unordered_map<RenderableID, uint32_t> entityToIndex;
    // Optional registered-world borrow, detached before that world is cleared/destroyed.
    ECSWorld*     registeredWorld = nullptr;
    uint64_t      contentVersion       = 0;
    uint64_t      cameraVersion        = 0;
    uint64_t      lastMaterialRevision = 0;
    FrustumPlanes lastFrustum{};
    view_id_type  lastCameraViewID       = 0;
    glm::vec3     lastCameraPosition     = {0.0f, 0.0f, 0.0f};
    bool          cameraCacheValid       = false;
    uint32_t      staticRenderableCount  = 0;
    uint32_t      dynamicRenderableCount = 0;
    bool          m_pendingSnapshotDirty = true;
    bool          m_snapshotDirty        = true;

    using BuilderRegistry = std::unordered_map<ECSWorld*, RenderExtractionSnapshotBuilder*>;
    static BuilderRegistry* liveBuilders;

    static BuilderRegistry& builderRegistry();

    static void detachWorld(ECSWorld& world) noexcept;

    void registerWithWorld(ECSWorld& world);

    void unregisterFromWorld();

    void resetPersistentState();

    uint32_t appendRenderable(RenderableID id, Entity entity, ssbo_id_type slot, bool isStatic);

    void removeRenderable(Entity entity, ssbo_id_type slot);

    static AABB transformBounds(const BoundsComponent& bounds, const glm::mat4& modelMatrix);

    bool updateCameraVersion();

    static glm::vec3 cameraWorldPosition(ECSWorld& world, Entity entity, const glm::mat4& viewMatrix);

    static uint64_t makeSortKey(const RenderableSnapshot& renderable);

    void updateCameraDepth(RenderableSnapshot& renderable) const;

    void populateMaterialFrameData(const gts::rendering::MaterialRuntime& materials);

    static void updateBounds(ECSWorld& world, Entity e, RenderableSnapshot& renderable);
};
