#pragma once

#include "RendererExecutionInputs.h"
class ECSWorld;
class IResourceProvider;

namespace gts::rendering
{

    void installRendererGeometrySceneFeature(ECSWorld&                      world,
                                             IResourceProvider*             resources,
                                             const RendererExecutionInputs& execution);
} // namespace gts::rendering
