#pragma once

#include <unordered_map>
#include <unordered_set>

#include "CameraDescriptionComponent.h"
#include "ECSWorld.h"

namespace gts::rendering
{
    struct CameraBindingLifecycleState
    {
        std::unordered_set<EntityId> refreshEntities;
        std::unordered_set<EntityId> cleanupEntities;
    };

    inline auto& cameraBindingLifecycleRegistry(ECSWorld* world = nullptr)
    {
        // Static worlds may outlive this storage during process shutdown.
        static bool alive = true;
        struct Registry : std::unordered_map<ECSWorld*, CameraBindingLifecycleState>
        {
            ~Registry() { alive = false; }
        };
        static Registry registry;
        if (world != nullptr && !registry.contains(world))
        {
            world->registerTeardownCallback([](ECSWorld& retiringWorld) noexcept
            {
                if (alive)
                    registry.erase(&retiringWorld);
            });
        }
        return registry;
    }

    inline CameraBindingLifecycleState& cameraBindingLifecycleState(ECSWorld& world)
    {
        auto& registry = cameraBindingLifecycleRegistry();
        if (auto it = registry.find(&world); it != registry.end())
            return it->second;

        return cameraBindingLifecycleRegistry(&world)[&world];
    }

    inline void resetCameraBindingLifecycleState(ECSWorld& world)
    {
        cameraBindingLifecycleRegistry().erase(&world);
    }

    inline std::unordered_set<EntityId> takeCameraRefreshes(ECSWorld& world)
    {
        auto& state = cameraBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.refreshEntities);
        return pending;
    }

    inline std::unordered_set<EntityId> takeCameraCleanupEntities(ECSWorld& world)
    {
        auto& state = cameraBindingLifecycleState(world);
        std::unordered_set<EntityId> pending;
        pending.swap(state.cleanupEntities);
        return pending;
    }

    inline void queueCameraRefresh(ECSWorld& world, Entity entity)
    {
        cameraBindingLifecycleState(world).refreshEntities.insert(entity.id);
    }

    inline void queueCameraCleanup(ECSWorld& world, Entity entity)
    {
        cameraBindingLifecycleState(world).cleanupEntities.insert(entity.id);
    }
}
