#include "RenderLifecycleState.h"
#include "RenderControllerMetrics.h"

#include "ECSWorld.h"

namespace gts::rendering
{
    namespace
    {
        struct RenderLifecycleState
        {
            CameraBindingLifecycleState   camera;
            GeometryBindingLifecycleState geometry;
            RenderInvalidationState       invalidation;
            RenderControllerMetrics       metrics;
        };

        // Static worlds may outlive this storage during process shutdown.
        bool registryAlive = true;
        struct Registry
        {
            std::unordered_map<ECSWorld*, RenderLifecycleState> worlds;
            ~Registry()
            {
                registryAlive = false;
            }
        };

        RenderLifecycleState& renderLifecycleState(ECSWorld& world)
        {
            static Registry registry;
            auto [it, inserted] = registry.worlds.try_emplace(&world);
            if (inserted)
            {
                world.registerTeardownCallback(
                    [](ECSWorld& retiringWorld) noexcept
                    {
                        if (registryAlive)
                            registry.worlds.erase(&retiringWorld);
                    });
            }
            return it->second;
        }
    } // namespace

    RenderControllerMetrics& renderControllerMetrics(ECSWorld& world)
    {
        return renderLifecycleState(world).metrics;
    }

    CameraBindingLifecycleState& cameraBindingLifecycleState(ECSWorld& world)
    {
        return renderLifecycleState(world).camera;
    }

    GeometryBindingLifecycleState& geometryBindingLifecycleState(ECSWorld& world)
    {
        return renderLifecycleState(world).geometry;
    }

    RenderInvalidationState& renderInvalidationState(ECSWorld& world)
    {
        return renderLifecycleState(world).invalidation;
    }
} // namespace gts::rendering
