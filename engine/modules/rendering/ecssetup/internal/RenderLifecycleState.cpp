#include "RenderLifecycleState.h"
#include "RenderControllerMetrics.h"

#include "WorldStorage.h"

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
        constexpr ecs::WorldSlot<RenderLifecycleState> lifecycle;
    } // namespace

    RenderControllerMetrics& renderControllerMetrics(ECSWorld& world)
    {
        return lifecycle.get(world).metrics;
    }

    CameraBindingLifecycleState& cameraBindingLifecycleState(ECSWorld& world)
    {
        return lifecycle.get(world).camera;
    }

    GeometryBindingLifecycleState& geometryBindingLifecycleState(ECSWorld& world)
    {
        return lifecycle.get(world).geometry;
    }

    RenderInvalidationState& renderInvalidationState(ECSWorld& world)
    {
        return lifecycle.get(world).invalidation;
    }
} // namespace gts::rendering
