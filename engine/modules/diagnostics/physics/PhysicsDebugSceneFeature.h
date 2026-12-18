#pragma once


#include "DebugDrawSceneFeature.h"
#include "EcsControllerContext.h"
#include "GtsScene.h"
#include "PhysicsDebugRenderer.h"

namespace gts::debugdraw
{
    inline void installPhysicsDebugFeature(GtsScene&                    scene,
                                           const EcsControllerContext&  ctx,
                                           const EcsExecutionSelection& defaultSelection,
                                           EcsSystemGroup               drawingGroup)
    {
        if (!scene.markSceneFeatureInstalled("physics_debug"))
            return;

        installDebugDrawFeature(scene, ctx, defaultSelection, drawingGroup);
        scene.getWorld().addControllerSystem<PhysicsDebugRenderer>(drawingGroup);
    }
}
