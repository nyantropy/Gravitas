#include "WalkerTerrain.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <variant>

#include "PhysicsWorld.h"

namespace gts::physics
{
    WalkerTerrain::WalkerTerrain(const PhysicsWorld&             physics,
                                 Entity                          entity,
                                 const ResolvedColliderShape&    capsule,
                                 const glm::vec3&                origin,
                                 const KinematicWalkerComponent& motion)
        : minGroundY(std::cos(motion.maxSlope)), physics(physics), entity(entity), moving(capsule),
          offset(capsule.center - glm::dvec3(origin)), stepHeight(motion.maxStepHeight),
          tolerance(4.0 * std::numeric_limits<float>::epsilon() * std::max(1.0, glm::length(capsule.center)))
    {
        const auto& segment   = std::get<RoundedSegment>(capsule.geometry);
        footOffset            = offset.y - std::abs(segment.halfAxis.y) - segment.radius;
        const auto horizontal = glm::dvec2(segment.halfAxis.x, segment.halfAxis.z);
        if (glm::length(horizontal) > 1e-5 * glm::length(segment.halfAxis))
            throw std::invalid_argument("A walker capsule must be upright");
        if (!std::isfinite(stepHeight) || stepHeight < 0.0 || !std::isfinite(motion.maxSlope) ||
            motion.maxSlope < 0.0f || motion.maxSlope >= glm::half_pi<float>())
            throw std::invalid_argument("Walking requires a nonnegative step height and a slope in [0, pi/2)");
    }

    std::optional<CapsuleSweepHit> WalkerTerrain::sweep(const glm::dvec3& position, const glm::dvec3& displacement)
    {
        moving.center = position + offset;
        return physics.sweepCapsule(moving, displacement, entity);
    }

    GroundContact WalkerTerrain::ground(const glm::dvec3& position, double reach)
    {
        const double distance = reach + tolerance;
        const auto   hit      = sweep(position, {0.0, -distance, 0.0});
        if (!hit || hit->penetrationDepth > 0.0 || hit->normal.y <= 0.0)
            return {};

        const double drop     = distance * hit->fraction;
        const bool   walkable = hit->normal.y >= minGroundY ||
                                (withinStep(position.y + footOffset - drop, hit->point.y) && hasTread(hit->point));
        return {walkable ? WalkerSupport::Walkable : WalkerSupport::Steep, hit->point.y, drop, hit->normal};
    }

    bool WalkerTerrain::withinStep(double from, double to) const
    {
        return to - from <= stepHeight + tolerance;
    }

    bool WalkerTerrain::hasTread(const glm::dvec3& point)
    {
        // The rounded cap can meet a stair edge at a steep angle for several
        // ticks. Verify a walkable tread directly over that point.
        auto above       = point - offset;
        above.y          = point.y - footOffset + tolerance;
        const auto tread = sweep(above, {0.0, -2.0 * tolerance, 0.0});
        return tread && tread->penetrationDepth == 0.0 && tread->normal.y >= minGroundY;
    }

    std::optional<glm::dvec3> WalkerTerrain::step(const glm::dvec3&        position,
                                                  const glm::dvec3&        forward,
                                                  double                   supportHeight,
                                                  const CapsuleSweepHit&   obstacle,
                                                  std::vector<glm::dvec3>& path)
    {
        // A cap contacting the top edge gives the exact lift needed under
        // an overhang. A vertical face alone only gives a lower bound.
        const double top  = obstacle.normal.y > 0.0 ? obstacle.point.y : supportHeight + stepHeight;
        double       lift = top - (position.y + footOffset);
        if (lift <= tolerance)
            return std::nullopt;
        if (const auto ceiling = sweep(position, {0.0, lift, 0.0}))
            lift *= ceiling->fraction;
        if (lift <= tolerance)
            return std::nullopt;

        auto raised = position;
        raised.y += lift;
        if (sweep(raised, forward))
            return std::nullopt;

        raised += forward;
        const auto landing = ground(raised, lift);
        // Measure the actual surfaces. The capsule foot can be well below the
        // top of the riser while only the rounded cap touches the edge.
        if (landing.kind != WalkerSupport::Walkable || !withinStep(supportHeight, landing.height) ||
            landing.drop >= lift)
            return std::nullopt;

        // Only accepted steps contribute to the path. Clearance probes never do.
        path.emplace_back(position.x, raised.y, position.z);
        path.push_back(raised);
        raised.y -= landing.drop;
        return raised;
    }
} // namespace gts::physics
