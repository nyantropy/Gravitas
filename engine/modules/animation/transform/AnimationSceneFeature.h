#pragma once

#include "EcsExecutionSelection.h"

class ECSWorld;
class GtsScene;

namespace gts::animation
{
    void installAnimationFeature(ECSWorld&                    world,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               simulationGroup);
    void installAnimationFeature(GtsScene&                    scene,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               simulationGroup);
} // namespace gts::animation
