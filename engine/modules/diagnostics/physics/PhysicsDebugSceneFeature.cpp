#include "PhysicsDebugSceneFeature.h"
#include "DebugDrawSceneFeature.h"
#include "GtsScene.h"
#include "ECSWorld.h"
#include "PhysicsDebugRenderer.h"

namespace gts::debugdraw
{
    void installPhysicsDebugFeature(GtsScene&                    scene,
                                    const EcsControllerContext&  ctx,
                                    const EcsExecutionSelection& defaultSelection,
                                    EcsSystemGroup               drawingGroup)
    {
        if (!scene.markSceneFeatureInstalled("physics_debug"))
            return;

        installDebugDrawFeature(scene, ctx, defaultSelection, drawingGroup);
        scene.getWorld().addControllerSystem<PhysicsDebugRenderer>(drawingGroup);
    }
} // namespace gts::debugdraw
