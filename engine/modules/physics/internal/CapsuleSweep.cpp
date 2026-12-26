#include "CapsuleSweep.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <variant>

#include "ClosestPoints.h"
#include "ColliderShape.h"
#include "MeshPlacement.h"
#include "MeshTriangle.h"

namespace gts::physics
{
    CapsuleSweep::CapsuleSweep(const ColliderShape& capsule, const glm::mat4& world, const glm::dvec3& displacement)
        : start(capsule, world), displacement(displacement), length(glm::length(displacement)),
          positionScale(glm::length(start.center) + glm::length(start.halfBounds))
    {
        if (!std::holds_alternative<Capsule>(capsule.geometry))
            throw std::invalid_argument("A capsule sweep requires a capsule");
        if (!std::isfinite(length))
            throw std::invalid_argument("Capsule displacement must be finite");

        const auto& segment  = std::get<RoundedSegment>(start.geometry);
        penetrationTolerance = (ContactScale - 1.0) * (glm::length(segment.halfAxis) + segment.radius);
    }

    template <class Obstacle> bool CapsuleSweep::advance(const Obstacle& obstacle)
    {
        const auto&   segment       = std::get<RoundedSegment>(start.geometry);
        auto          moving        = start;
        double        time          = 0.0;
        constexpr int maxIterations = 64;
        for (int i = 0; i < maxIterations; ++i)
        {
            ColliderContact sample;
            obstacle.overlaps(moving, &sample);
            const double tolerance   = DirectionTolerance * (positionScale + length * time);
            const bool   penetrating = time == 0.0 && sample.separation < -penetrationTolerance;
            const double closing     = -glm::dot(displacement, sample.normal);
            if (!penetrating && closing <= DirectionTolerance * length)
                return false;

            if (sample.separation > tolerance)
            {
                // The plane through the nearest obstacle point supports this convex
                // shape. No earlier impact is possible than closing its current gap.
                if (sample.separation > closing * (fraction - time) + tolerance)
                    return false;
                time          = std::min(fraction, time + sample.separation / closing);
                moving.center = start.center + time * displacement;
                continue;
            }

            // Near a tangent, roundoff can leave a small closing speed. Check
            // whether the gap actually decreases beyond roundoff before blocking.
            const double probeGap = 4.0 * tolerance;
            if (!penetrating && closing <= length * std::sqrt(probeGap / segment.radius))
            {
                moving.center += displacement * (probeGap / closing);
                ColliderContact beyond;
                obstacle.overlaps(moving, &beyond);
                if (beyond.separation >= sample.separation - tolerance)
                    return false;
            }

            if (!penetrating)
                sample.separation = 0.0;
            if (contact && time == fraction && sample.separation >= contact->separation)
                return false;
            fraction = time;
            contact  = sample;
            return true;
        }
        throw std::runtime_error("Capsule sweep failed to converge");
    }

    // A resting capsule can be a float rounding error inside a supporting
    // plane. Crossing a coplanar edge must not turn that into a wall.
    bool CapsuleSweep::staysOutside(const glm::dvec3& center, const glm::dvec3& axis, double halfExtent) const
    {
        const auto&  segment  = std::get<RoundedSegment>(start.geometry);
        const double distance = glm::dot(start.center - center, axis);
        const double reach    = halfExtent + segment.radius + std::abs(glm::dot(segment.halfAxis, axis));
        const double speed    = glm::dot(displacement, axis);
        return std::abs(distance) >= reach - penetrationTolerance &&
               (distance < 0.0 ? -speed : speed) >= -DirectionTolerance * length;
    }

    bool CapsuleSweep::test(const ResolvedColliderShape& obstacle)
    {
        if (obstacle.role == ColliderRole::Trigger)
            return false;
        if (const auto* mesh = std::get_if<MeshPlacement>(&obstacle.geometry))
            return mesh->sweep(*this);
        if (const auto* box = std::get_if<OrientedBox>(&obstacle.geometry))
        {
            for (int i = 0; i < 3; ++i)
                if (staysOutside(obstacle.center, box->axes[i], box->halfSize[i]))
                    return false;
        }
        return advance(obstacle);
    }

    bool CapsuleSweep::testTriangle(const MeshPlacement& mesh, const glm::uvec3& indices)
    {
        const MeshTriangle triangle(mesh, indices);
        return !staysOutside(triangle.vertices[0], triangle.normal, 0.0) && advance(triangle);
    }
} // namespace gts::physics
