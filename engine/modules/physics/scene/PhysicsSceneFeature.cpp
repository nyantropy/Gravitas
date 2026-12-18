#include "PhysicsSceneFeature.h"

#include "PhysicsControllerContext.h"
#include "EcsControllerContext.h"
#include "GtsScene.h"
#include "PhysicsSystem.h"
#include "PhysicsWorld.h"
#include "ScenePhysicsBinding.h"
#include "TransformSceneFeature.h"

namespace gts::physics
{
    void installPhysicsFeature(GtsScene&                    scene,
                               EcsControllerContext&        ctx,
                               const EcsExecutionSelection& defaultSelection,
                               const EcsSystemGroup         simulationGroup)
    {
        if (!scene.markSceneFeatureInstalled("physics"))
            return;

        gts::transform::installTransformRuntime(scene, defaultSelection);

        PhysicsWorld& physicsWorld = scene.createSceneResource<PhysicsWorld>();
        scene.createSceneResource<detail::ScenePhysicsBinding>(physicsWorld);
        gts::physics::controllerContext(ctx).physics = &physicsWorld;

        scene.getWorld().addSimulationSystem<PhysicsSystem>(simulationGroup, physicsWorld);
    }
} // namespace gts::physics
