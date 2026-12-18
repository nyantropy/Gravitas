#pragma once

#include "ECSSimulationSystem.h"

// adjusted to operate on individual entities instead of globally,
// likely needs further expansion in the future, but for simple transformations, this works well enough
class TransformAnimationSystem : public ECSSimulationSystem
{
    public:
    void update(const EcsSimulationContext& ctx) override;
};
