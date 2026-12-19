#pragma once

#include "RendererExecutionInputs.h"
class ECSWorld;
class IResourceProvider;

namespace gts::rendering
{
    void resetRendererCameraSceneFeature(ECSWorld& world);

    void installRendererCameraSceneFeature(ECSWorld&                      world,
                                           IResourceProvider*             resources,
                                           const RendererExecutionInputs& execution);
} // namespace gts::rendering
