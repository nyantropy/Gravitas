#include "DebugDrawSceneFeature.h"
#include "DebugDrawSystem.h"
#include "GtsScene.h"
#include "ECSWorld.h"

namespace gts::debugdraw
{
    void installDebugDrawFeature(GtsScene& scene,
                                 const EcsControllerContext&,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               drawingGroup)
    {
        if (!scene.markSceneFeatureInstalled("debugdraw"))
            return;

        if (!scene.getWorld().hasConfiguredDefaultExecutionSelection())
            scene.getWorld().configureDefaultExecutionSelection(defaultSelection);
        scene.getWorld().addControllerSystem<DebugDrawSystem>(drawingGroup);
    }
} // namespace gts::debugdraw
