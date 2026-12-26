#pragma once

#include <span>

#include "GlmConfig.h"

namespace gts::physics
{
    struct ColliderShape;

    enum class TriggerCrossing
    {
        None,
        PositiveZ,
        NegativeZ
    };

    // First crossing of the box trigger's local XY rectangle, in path order.
    [[nodiscard]] TriggerCrossing
    queryTriggerCrossing(const ColliderShape& trigger, const glm::mat4& world, std::span<const glm::dvec3> path);
} // namespace gts::physics
