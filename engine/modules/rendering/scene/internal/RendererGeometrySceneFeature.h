#pragma once

#include "RendererExecutionInputs.h"
class ECSWorld;
class IResourceProvider;

namespace gts::rendering
{

    void resetRendererGeometrySceneFeature(ECSWorld& world);

    void installRendererGeometrySceneFeature(ECSWorld&                      world,
                                             IResourceProvider*             resources,
                                             const RendererExecutionInputs& execution);
} // namespace gts::rendering
