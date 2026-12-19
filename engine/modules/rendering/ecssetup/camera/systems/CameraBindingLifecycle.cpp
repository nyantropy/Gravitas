#include "CameraBindingLifecycle.h"

namespace gts::rendering
{
    void resetCameraBindingLifecycleState(ECSWorld& world)
    {
        cameraBindingLifecycleState(world) = {};
    }

    std::unordered_set<EntityId> takeCameraRefreshes(ECSWorld& world)
    {
        auto&                        state = cameraBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.refreshEntities);
        return pending;
    }

    std::unordered_set<EntityId> takeCameraCleanupEntities(ECSWorld& world)
    {
        auto&                        state = cameraBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.cleanupEntities);
        return pending;
    }

    void queueCameraRefresh(ECSWorld& world, Entity entity)
    {
        cameraBindingLifecycleState(world).refreshEntities.insert(entity.id);
    }

    void queueCameraCleanup(ECSWorld& world, Entity entity)
    {
        cameraBindingLifecycleState(world).cleanupEntities.insert(entity.id);
    }
} // namespace gts::rendering
