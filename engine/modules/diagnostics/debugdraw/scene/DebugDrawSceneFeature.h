#pragma once
#include "EcsExecutionSelection.h"
class GtsScene;
struct EcsControllerContext;
namespace gts::debugdraw
{
    void installDebugDrawFeature(GtsScene&                    scene,
                                 const EcsControllerContext&  ctx,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               drawingGroup);
}
