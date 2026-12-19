#pragma once

#include "MaterialRuntimeAccess.h"

#include <limits>
#include <unordered_set>
#include <vector>

#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "MaterialReferenceComponent.h"
#include "MaterialRuntime.h"
#include "MeshGpuComponent.h"
#include "QuadMeshComponent.h"
#include "RenderDirtyComponent.h"
#include "RenderGpuComponent.h"
#include "RenderInvalidationLifecycle.h"
#include "StaticMeshComponent.h"
#include "WorldTextComponent.h"
#include "WorldTextRuntimeComponent.h"

#include "RenderLifecycleState.h"

namespace gts::rendering
{

    struct RenderTransformSyncQueueStats
    {
        uint32_t queueAttempts       = 0;
        uint32_t queueDeduplications = 0;
    };

    void resetGeometryBindingLifecycleState(ECSWorld& world);

    std::unordered_set<EntityId> takeStaticMeshRefreshes(ECSWorld& world);

    std::unordered_set<EntityId> takeQuadMeshRefreshes(ECSWorld& world);

    std::unordered_set<EntityId> takeDynamicMeshRefreshes(ECSWorld& world);

    std::unordered_set<EntityId> takeMaterialRefreshes(ECSWorld& world);

    std::unordered_set<EntityId> takeRenderObjectRefreshes(ECSWorld& world);

    std::unordered_set<EntityId> takeRenderableCleanupEntities(ECSWorld& world);

    bool queueRenderTransformSync(ECSWorld& world, Entity entity);

    std::vector<EntityId> takeRenderTransformSyncs(ECSWorld& world);

    RenderTransformSyncQueueStats takeRenderTransformSyncQueueStats(ECSWorld& world);

    void queueMaterialRefresh(ECSWorld& world, Entity entity);

    MaterialInstanceHandle registerMaterialUser(ECSWorld&              world,
                                                Entity                 entity,
                                                MaterialInstanceHandle requestedMaterial,
                                                bool                   queueSync = true);

    void unregisterMaterialUser(ECSWorld& world, Entity entity);

    std::vector<Entity> materialUsers(ECSWorld& world, MaterialInstanceHandle material);

    void queueRenderObjectRefresh(ECSWorld& world, Entity entity);

    void queueStaticMeshRefresh(ECSWorld& world, Entity entity);

    void queueQuadMeshRefresh(ECSWorld& world, Entity entity);

    void queueDynamicMeshRefresh(ECSWorld& world, Entity entity);

    void queueDynamicMeshGeometryRefresh(ECSWorld& world, Entity entity);

    void queueRenderableCleanup(ECSWorld& world, Entity entity);

    void markMeshRepresentationDirty(ECSWorld& world, Entity entity);

    void markMaterialRepresentationDirty(ECSWorld& world, Entity entity);

    void markObjectDataDirty(ECSWorld& world, Entity entity);

    bool hasRenderableGeometryDescriptor(ECSWorld& world, Entity entity);

    bool worldTextMaterialDescriptorUsable(ECSWorld& world, Entity entity);

    bool hasRenderableMaterialDescriptor(ECSWorld& world, Entity entity);

    bool hasRenderableDescriptor(ECSWorld& world, Entity entity);

    bool meshGpuReady(ECSWorld& world, Entity entity);

    bool materialGpuReady(ECSWorld& world, Entity entity);

    void scheduleMeshGpuCleanup(ECSWorld& world, ECSWorld::EntityCommandBuffer& commands, Entity entity);

    void scheduleRenderObjectCleanup(ECSWorld& world, ECSWorld::EntityCommandBuffer& commands, Entity entity);

} // namespace gts::rendering
