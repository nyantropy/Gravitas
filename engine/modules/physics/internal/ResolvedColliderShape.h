#pragma once

#include <variant>

#include "ColliderShape.h"
#include "GlmConfig.h"
#include "MeshPlacement.h"

namespace gts::physics
{
    struct ColliderContact;

    struct OrientedBox
    {
        glm::dmat3 axes;
        glm::dvec3 halfSize;
    };

    // A sphere is a capsule with a zero-length centre segment.
    struct RoundedSegment
    {
        glm::dvec3 halfAxis;
        double     radius;
    };

    struct ResolvedColliderShape
    {
        ResolvedColliderShape(const ColliderShape& shape, const glm::mat4& world);

        // Return the simulation's overlap decision. When requested, measure the
        // original surfaces even on a miss, before applying the contact tolerance.
        bool overlaps(const ResolvedColliderShape& other, ColliderContact* contact = nullptr) const;

        ColliderRole                                             role;
        glm::dvec3                                               center;
        glm::dvec3                                               halfBounds;
        std::variant<OrientedBox, RoundedSegment, MeshPlacement> geometry;
    };
} // namespace gts::physics
