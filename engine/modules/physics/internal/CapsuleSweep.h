#pragma once

#include <optional>

#include "ColliderContact.h"
#include "ColliderShape.h"
#include "GlmConfig.h"
#include "ResolvedColliderShape.h"

namespace gts::physics
{
    struct MeshPlacement;

    struct CapsuleSweep
    {
        CapsuleSweep(const ColliderShape& capsule, const glm::mat4& world, const glm::dvec3& displacement);

        // A successful test replaces the current best contact and shortens the remaining search.
        bool test(const ResolvedColliderShape& obstacle);
        bool testTriangle(const MeshPlacement& mesh, const glm::uvec3& indices);

        const ResolvedColliderShape    start;
        const glm::dvec3               displacement;
        double                         fraction = 1.0;
        std::optional<ColliderContact> contact;

        private:
        const double length;
        const double positionScale;
        double       penetrationTolerance;

        bool staysOutside(const glm::dvec3& center, const glm::dvec3& axis, double halfExtent) const;
        template <class Obstacle> bool advance(const Obstacle& obstacle);
    };
} // namespace gts::physics
