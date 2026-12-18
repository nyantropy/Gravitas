#include "AnimationSceneFeature.h"

#include "ECSWorld.h"
#include "GtsScene.h"
#include "TransformAnimationSystem.h"

namespace gts::animation
{
    void installAnimationFeature(ECSWorld&                    world,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               simulationGroup)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(defaultSelection);
        world.addSimulationSystem<TransformAnimationSystem>(simulationGroup);
    }

    void installAnimationFeature(GtsScene&                    scene,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               simulationGroup)
    {
        if (!scene.markSceneFeatureInstalled("animation"))
        {
            return;
        }

        installAnimationFeature(scene.getWorld(), defaultSelection, simulationGroup);
    }
} // namespace gts::animation
