#include "GeometryBindingLifecycle.h"

namespace gts::rendering
{
    namespace
    {
        void removeIndexedMaterialUser(GeometryBindingLifecycleState& state,
                                       EntityId                       entityId,
                                       MaterialInstanceHandle         material)
        {
            auto usersIt = state.materialUserIndex.usersByMaterial.find(material);
            if (usersIt == state.materialUserIndex.usersByMaterial.end())
                return;

            if (usersIt->second.erase(entityId) != 0)
                state.materialMetrics.referenceRemoves += 1;

            if (usersIt->second.empty())
                state.materialUserIndex.usersByMaterial.erase(usersIt);
        }
    } // namespace

    void resetGeometryBindingLifecycleState(ECSWorld& world)
    {
        geometryBindingLifecycleState(world) = {};
        resetRenderInvalidationState(world);
    }

    std::unordered_set<EntityId> takeStaticMeshRefreshes(ECSWorld& world)
    {
        auto&                        state = geometryBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.staticMeshRefreshEntities);
        return pending;
    }

    std::unordered_set<EntityId> takeQuadMeshRefreshes(ECSWorld& world)
    {
        auto&                        state = geometryBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.quadMeshRefreshEntities);
        return pending;
    }

    std::unordered_set<EntityId> takeDynamicMeshRefreshes(ECSWorld& world)
    {
        auto&                        state = geometryBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.dynamicMeshRefreshEntities);
        return pending;
    }

    std::unordered_set<EntityId> takeMaterialRefreshes(ECSWorld& world)
    {
        auto&                        state = geometryBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.materialRefreshEntities);
        return pending;
    }

    std::unordered_set<EntityId> takeRenderObjectRefreshes(ECSWorld& world)
    {
        auto&                        state = geometryBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.renderObjectRefreshEntities);
        return pending;
    }

    std::unordered_set<EntityId> takeRenderableCleanupEntities(ECSWorld& world)
    {
        auto&                        state = geometryBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.cleanupEntities);
        return pending;
    }

    bool queueRenderTransformSync(ECSWorld& world, Entity entity)
    {
        if (!validInvalidationEntity(entity))
            return false;

        GeometryBindingLifecycleState& state = geometryBindingLifecycleState(world);
        state.renderTransformSyncQueueAttempts += 1;
        ensureRenderQueueFlagCapacity(state.renderTransformSyncFlags, entity.id);
        uint8_t& queued = state.renderTransformSyncFlags[static_cast<size_t>(entity.id)];
        if (queued != 0)
        {
            state.renderTransformSyncQueueDeduplications += 1;
            return false;
        }

        queued = 1;
        state.renderTransformSyncEntities.push_back(entity.id);
        return true;
    }

    std::vector<EntityId> takeRenderTransformSyncs(ECSWorld& world)
    {
        GeometryBindingLifecycleState& state = geometryBindingLifecycleState(world);
        std::vector<EntityId>          pending;
        pending.swap(state.renderTransformSyncEntities);
        for (EntityId id : pending)
        {
            const size_t index = static_cast<size_t>(id);
            if (index < state.renderTransformSyncFlags.size())
                state.renderTransformSyncFlags[index] = 0;
        }
        return pending;
    }

    RenderTransformSyncQueueStats takeRenderTransformSyncQueueStats(ECSWorld& world)
    {
        GeometryBindingLifecycleState& state = geometryBindingLifecycleState(world);
        RenderTransformSyncQueueStats  stats{state.renderTransformSyncQueueAttempts,
                                             state.renderTransformSyncQueueDeduplications};
        state.renderTransformSyncQueueAttempts       = 0;
        state.renderTransformSyncQueueDeduplications = 0;
        return stats;
    }

    void queueMaterialRefresh(ECSWorld& world, Entity entity)
    {
        geometryBindingLifecycleState(world).materialRefreshEntities.insert(entity.id);
    }

    MaterialInstanceHandle
    registerMaterialUser(ECSWorld& world, Entity entity, MaterialInstanceHandle requestedMaterial, bool queueSync)
    {
        MaterialRuntime&               materials = materialRuntime(world);
        const MaterialInstanceHandle   material  = materials.resolveInstanceHandle(requestedMaterial);
        GeometryBindingLifecycleState& state     = geometryBindingLifecycleState(world);
        auto&                          byEntity  = state.materialUserIndex.materialByEntity;

        auto existing = byEntity.find(entity.id);
        if (existing != byEntity.end() && existing->second == material)
            return material;

        if (existing != byEntity.end())
            removeIndexedMaterialUser(state, entity.id, existing->second);

        auto& users = state.materialUserIndex.usersByMaterial[material];
        if (users.insert(entity.id).second)
            state.materialMetrics.referenceAdds += 1;
        byEntity[entity.id] = material;

        if (queueSync)
            gts::rendering::MaterialRuntimeAccess::queueMaterialSync(materials, material);
        return material;
    }

    void unregisterMaterialUser(ECSWorld& world, Entity entity)
    {
        GeometryBindingLifecycleState& state    = geometryBindingLifecycleState(world);
        auto&                          byEntity = state.materialUserIndex.materialByEntity;
        auto                           existing = byEntity.find(entity.id);
        if (existing == byEntity.end())
            return;

        removeIndexedMaterialUser(state, entity.id, existing->second);
        byEntity.erase(existing);
    }

    std::vector<Entity> materialUsers(ECSWorld& world, MaterialInstanceHandle material)
    {
        GeometryBindingLifecycleState& state = geometryBindingLifecycleState(world);
        std::vector<Entity>            users;
        auto                           usersIt = state.materialUserIndex.usersByMaterial.find(material);
        if (usersIt == state.materialUserIndex.usersByMaterial.end())
            return users;

        users.reserve(usersIt->second.size());
        for (EntityId entityId : usersIt->second)
            users.push_back(Entity{entityId});
        return users;
    }

    void queueRenderObjectRefresh(ECSWorld& world, Entity entity)
    {
        geometryBindingLifecycleState(world).renderObjectRefreshEntities.insert(entity.id);
    }

    void queueStaticMeshRefresh(ECSWorld& world, Entity entity)
    {
        auto& state = geometryBindingLifecycleState(world);
        state.staticMeshRefreshEntities.insert(entity.id);
        state.renderObjectRefreshEntities.insert(entity.id);
    }

    void queueQuadMeshRefresh(ECSWorld& world, Entity entity)
    {
        auto& state = geometryBindingLifecycleState(world);
        state.quadMeshRefreshEntities.insert(entity.id);
        state.renderObjectRefreshEntities.insert(entity.id);
    }

    void queueDynamicMeshRefresh(ECSWorld& world, Entity entity)
    {
        auto& state = geometryBindingLifecycleState(world);
        state.dynamicMeshRefreshEntities.insert(entity.id);
        state.renderObjectRefreshEntities.insert(entity.id);
    }

    void queueDynamicMeshGeometryRefresh(ECSWorld& world, Entity entity)
    {
        geometryBindingLifecycleState(world).dynamicMeshRefreshEntities.insert(entity.id);
    }

    void queueRenderableCleanup(ECSWorld& world, Entity entity)
    {
        auto& state = geometryBindingLifecycleState(world);
        state.cleanupEntities.insert(entity.id);
        state.renderObjectRefreshEntities.insert(entity.id);
    }

    void markMeshRepresentationDirty(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<RenderDirtyComponent>(entity))
            world.getComponent<RenderDirtyComponent>(entity).meshDirty = true;
        queueRenderSnapshotDirty(world, entity);
    }

    void markMaterialRepresentationDirty(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<RenderDirtyComponent>(entity))
        {
            RenderDirtyComponent& dirty = world.getComponent<RenderDirtyComponent>(entity);
            dirty.materialDirty         = true;
        }
        queueRenderSnapshotDirty(world, entity);
    }

    void markObjectDataDirty(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<RenderDirtyComponent>(entity))
            world.getComponent<RenderDirtyComponent>(entity).objectDataDirty = true;
        queueRenderSnapshotDirty(world, entity);
    }

    bool hasRenderableGeometryDescriptor(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<StaticMeshComponent>(entity))
            return true;

        if (world.hasComponent<QuadMeshComponent>(entity))
            return true;

        if (world.hasComponent<DynamicMeshComponent>(entity))
        {
            const DynamicMeshComponent& mesh = world.getComponent<DynamicMeshComponent>(entity);
            return !mesh.vertices.empty() && !mesh.indices.empty();
        }

        if (world.hasComponent<WorldTextComponent>(entity))
        {
            const WorldTextComponent& text = world.getComponent<WorldTextComponent>(entity);
            return !text.fontPath.empty() && !text.text.empty();
        }

        return false;
    }

    bool worldTextMaterialDescriptorUsable(ECSWorld& world, Entity entity)
    {
        if (!world.hasComponent<WorldTextComponent>(entity))
            return false;

        const WorldTextComponent& text = world.getComponent<WorldTextComponent>(entity);
        return !text.fontPath.empty() && !text.text.empty();
    }

    bool hasRenderableMaterialDescriptor(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<MaterialReferenceComponent>(entity))
            return true;

        return worldTextMaterialDescriptorUsable(world, entity);
    }

    bool hasRenderableDescriptor(ECSWorld& world, Entity entity)
    {
        return hasRenderableGeometryDescriptor(world, entity) && hasRenderableMaterialDescriptor(world, entity);
    }

    bool meshGpuReady(ECSWorld& world, Entity entity)
    {
        return world.hasComponent<MeshGpuComponent>(entity) && world.getComponent<MeshGpuComponent>(entity).meshID != 0;
    }

    bool materialGpuReady(ECSWorld& world, Entity entity)
    {
        if (!world.hasComponent<MaterialReferenceComponent>(entity))
            return false;

        const MaterialReferenceComponent& reference = world.getComponent<MaterialReferenceComponent>(entity);
        const MaterialGpuState*           state =
            gts::rendering::MaterialRuntimeAccess::getGpuState(materialRuntime(world), reference.material);
        return state != nullptr && state->baseColorTextureID != 0;
    }

    void scheduleMeshGpuCleanup(ECSWorld& world, ECSWorld::EntityCommandBuffer& commands, Entity entity)
    {
        if (world.hasComponent<MeshGpuComponent>(entity))
            commands.removeComponent<MeshGpuComponent>(entity);
    }

    void scheduleRenderObjectCleanup(ECSWorld& world, ECSWorld::EntityCommandBuffer& commands, Entity entity)
    {
        if (world.hasComponent<RenderDirtyComponent>(entity))
            commands.removeComponent<RenderDirtyComponent>(entity);
        if (world.hasComponent<RenderGpuComponent>(entity))
            commands.removeComponent<RenderGpuComponent>(entity);
    }
} // namespace gts::rendering
