#pragma once

#include <cstddef>

#include "Entity.h"
#include "GlmConfig.h"

namespace gts::physics
{
    struct CapsuleSweepHit
    {
        Entity      entity;
        std::size_t shapeIndex;
        double      fraction; // Fraction of the requested translation, in [0, 1].
        glm::dvec3  point;
        glm::dvec3  normal;           // World-space direction out of the obstacle.
        double      penetrationDepth; // Positive only when starting inside a solid.
    };
} // namespace gts::physics
