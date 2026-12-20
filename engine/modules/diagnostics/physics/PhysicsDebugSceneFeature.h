#pragma once
#include "EcsExecutionSelection.h"
class GtsScene;
struct EcsControllerContext;
namespace gts::debugdraw
{
    void installPhysicsDebugFeature(GtsScene&                    scene,
                                    const EcsControllerContext&  ctx,
                                    const EcsExecutionSelection& defaultSelection,
                                    EcsSystemGroup               drawingGroup);
}
