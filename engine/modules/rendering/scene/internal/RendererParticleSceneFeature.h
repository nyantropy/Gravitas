#pragma once

#include "RendererExecutionInputs.h"

class ECSWorld;

namespace gts::rendering
{
    void installRendererParticleSceneFeature(ECSWorld& world, const RendererExecutionInputs& execution);
}
