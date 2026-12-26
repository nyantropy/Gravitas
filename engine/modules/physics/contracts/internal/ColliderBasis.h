#pragma once

#include "GlmConfig.h"

namespace gts::physics
{
    struct ColliderShape;

    struct ColliderBasis
    {
        ColliderBasis(const ColliderShape& shape, const glm::mat4& world);

        glm::dmat3 axes;
        glm::dvec3 scale;
    };
} // namespace gts::physics
