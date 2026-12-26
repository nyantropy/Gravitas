#pragma once

#include "ColliderShape.h"
#include "GlmConfig.h"

namespace gts::physics
{
    struct ColliderContact
    {
        glm::dvec3 pointA;
        glm::dvec3 pointB;
        glm::dvec3 normal;     // Unit direction in which to move B out of A.
        double     separation; // Positive gap, zero at contact, negative inside.

        [[nodiscard]] double penetrationDepth() const;
    };

    [[nodiscard]] ColliderContact queryColliderContact(const ColliderShape& a,
                                                       const glm::mat4&     worldA,
                                                       const ColliderShape& b,
                                                       const glm::mat4&     worldB);
} // namespace gts::physics
