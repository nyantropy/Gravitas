#include "ScenePhysics.h"

#include "GtsScene.h"
#include "ScenePhysicsBinding.h"

namespace gts::physics
{
    IGtsPhysicsModule* findScenePhysics(GtsScene& scene)
    {
        const auto* binding = scene.findSceneResource<detail::ScenePhysicsBinding>();
        return binding != nullptr ? &binding->physics : nullptr;
    }

    const IGtsPhysicsModule* findScenePhysics(const GtsScene& scene)
    {
        const auto* binding = scene.findSceneResource<detail::ScenePhysicsBinding>();
        return binding != nullptr ? &binding->physics : nullptr;
    }

    IGtsPhysicsModule& requireScenePhysics(GtsScene& scene)
    {
        return scene.requireSceneResource<detail::ScenePhysicsBinding>().physics;
    }

    const IGtsPhysicsModule& requireScenePhysics(const GtsScene& scene)
    {
        return scene.requireSceneResource<detail::ScenePhysicsBinding>().physics;
    }
} // namespace gts::physics
