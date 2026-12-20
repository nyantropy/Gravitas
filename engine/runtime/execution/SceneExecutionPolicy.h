#pragma once

#include "SceneExecutionProfile.h"
#include "RendererExecutionInputs.h"

class ECSWorld;

namespace gts::execution
{
    // Establish the runtime default once, without replacing active selections or
    // an explicitly supplied default. World clear restores this same default.
    void ensureExecutionPolicy(ECSWorld& world);

    const SceneExecutionPolicy& sceneExecutionPolicy(const ECSWorld& world);
    FrameBuildMode              selectFrameBuildMode(const EcsExecutionSelection& selection);

    gts::rendering::RendererExecutionInputs rendererExecutionInputs();
} // namespace gts::execution
