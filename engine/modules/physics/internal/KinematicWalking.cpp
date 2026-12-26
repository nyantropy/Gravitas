#include "KinematicWalking.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <variant>

#include "ClosestPoints.h"
#include "KinematicWalkerComponent.h"
#include "ResolvedColliderShape.h"
#include "WalkerTerrain.h"

namespace gts::physics
{
    // Project through the tangent plane without subtracting nearly
    // equal vectors on head-on impacts.
    static glm::dvec3 alongPlane(const glm::dvec3& vector, const glm::dvec3& normal)
    {
        return glm::cross(normal, glm::cross(vector, normal));
    }

    // Preserve desired horizontal travel along a walkable grade.
    static double gradeRise(const glm::dvec3& travel, const glm::dvec3& normal)
    {
        return -(normal.x * travel.x + normal.z * travel.z) / normal.y;
    }

    static bool recover(WalkerTerrain& terrain, glm::dvec3& position, double radius)
    {
        constexpr int maxCorrections = 8;
        glm::dvec3    previousNormal(0.0);
        // Recheck the position the float transform will actually publish.
        position = glm::vec3(position);
        for (int i = 0; i <= maxCorrections; ++i)
        {
            const auto hit = terrain.sweep(position, glm::dvec3(0.0));
            if (!hit)
                return true;
            if (i == maxCorrections)
                break;
            const auto& normal = hit->normal;
            // In a tight corner a push along the new normal can re-enter
            // the last wall. Escape along that wall, checking other solids
            // at least once per radius even for almost parallel faces.
            auto direction = normal;
            if (glm::dot(normal, previousNormal) < 0.0)
            {
                direction           = alongPlane(normal, previousNormal);
                const double length = glm::length(direction);
                if (length <= DirectionTolerance)
                    break;
                direction /= length;
            }
            const double distance = hit->penetrationDepth / glm::dot(normal, direction);
            position += std::min(distance, radius) * direction;
            if (distance <= radius)
                previousNormal = normal;
            // Rounding back into the surface would repeat the same correction.
            glm::vec3       rounded(position);
            constexpr float infinity = std::numeric_limits<float>::infinity();
            for (int axis = 0; axis < 3; ++axis)
            {
                if ((rounded[axis] - position[axis]) * direction[axis] < 0.0)
                    rounded[axis] = std::nextafter(rounded[axis], direction[axis] < 0.0 ? -infinity : infinity);
            }
            position = rounded;
        }
        return false;
    }

    std::optional<glm::vec3> walkCapsule(const PhysicsWorld&          physics,
                                         Entity                       entity,
                                         const ResolvedColliderShape& capsule,
                                         const glm::vec3&             origin,
                                         KinematicWalkerComponent&    motion,
                                         float                        dt)
    {
        WalkerTerrain terrain(physics, entity, capsule, origin, motion);
        if (!std::isfinite(motion.fallSpeed) || motion.fallSpeed < 0.0f || !std::isfinite(motion.desiredVelocity.x) ||
            !std::isfinite(motion.desiredVelocity.y))
            throw std::invalid_argument("Walking requires finite velocities and nonnegative fall speed");

        constexpr double gravity   = 9.81;
        const double     radius    = std::get<RoundedSegment>(capsule.geometry).radius;
        const double     fallSpeed = motion.fallSpeed + gravity * dt;
        motion.fallSpeed           = 0.0f;
        motion.support             = WalkerSupport::Unsupported;
        motion.path.clear();
        glm::dvec3 position(origin);
        if (!recover(terrain, position, radius))
            return std::nullopt;

        motion.path.emplace_back(origin);
        const auto recordPosition = [&]()
        {
            if (position != motion.path.back())
                motion.path.push_back(position);
        };
        recordPosition();
        const auto   start        = position;
        auto         support      = terrain.ground(position);
        const auto   desired      = motion.desiredVelocity;
        const double speedY       = support.kind == WalkerSupport::Walkable ? 0.0 : -fallSpeed;
        const auto   displacement = glm::dvec3(desired.x, speedY, desired.y) * static_cast<double>(dt);
        if (displacement == glm::dvec3(0.0))
        {
            motion.support = support.kind;
            return glm::vec3(position);
        }

        auto remaining = displacement;
        if (support.normal.y >= terrain.minGroundY)
            remaining.y = std::min(0.0, gradeRise(remaining, support.normal));
        glm::dvec3    previousNormal(0.0);
        constexpr int maxSlides = 6;
        for (int i = 0; i < maxSlides; ++i)
        {
            const auto hit = terrain.sweep(position, remaining);
            if (!hit)
            {
                position += remaining;
                break;
            }

            position += hit->fraction * remaining;
            recordPosition();
            remaining *= 1.0 - hit->fraction;
            const auto& normal = hit->normal;
            // A rounded edge may have a shallow contact normal even when the
            // actual tread lies above the step limit.
            const bool grounded = support.kind == WalkerSupport::Walkable;
            const bool tooHigh  = grounded && !terrain.withinStep(support.height, hit->point.y);
            if (normal.y >= terrain.minGroundY && !(tooHigh && terrain.hasTread(hit->point)))
            {
                remaining.y = gradeRise(remaining, normal);
                support     = {WalkerSupport::Walkable, hit->point.y, 0.0, normal};
            }
            else
            {
                if (grounded && !tooHigh && normal.y >= 0.0)
                {
                    const glm::dvec3 forward(remaining.x, 0.0, remaining.z);
                    if (const auto stepped = terrain.step(position, forward, support.height, *hit, motion.path))
                    {
                        position = *stepped;
                        break;
                    }
                }
                if (normal.y > 0.0 && (normal.x != 0.0 || normal.z != 0.0))
                {
                    // Input may follow the contour of a steep slope but cannot
                    // drive the capsule uphill. Gravity still slides downhill.
                    const auto wall = glm::normalize(glm::dvec3(normal.x, 0.0, normal.z));
                    if (glm::dot(remaining, wall) < 0.0)
                        remaining = alongPlane(remaining, wall);
                    if (remaining.y > 0.0)
                        remaining.y = 0.0;
                }
                if (glm::dot(remaining, normal) < 0.0)
                    remaining = alongPlane(remaining, normal);
            }

            // When the second plane pushes back into the first, the only
            // common tangent is their crease. Opposing planes leave no inward motion.
            if (hit->fraction == 0.0 && glm::dot(remaining, previousNormal) < 0.0)
            {
                const auto   crease  = glm::cross(previousNormal, normal);
                const double length2 = glm::dot(crease, crease);
                if (length2 > DirectionTolerance * DirectionTolerance)
                    remaining = crease * (glm::dot(remaining, crease) / length2);
                else
                    remaining = glm::dvec3(0.0);
            }
            previousNormal = normal;

            // Gravity may legitimately carry the walker against uphill input.
            if (glm::dot(remaining, displacement) <= 0.0 && !(speedY < 0.0 && remaining.y < 0.0))
                break;
        }

        recordPosition();
        if (support.kind == WalkerSupport::Walkable)
        {
            // A rounded lip or convex crest can end before the tangent does.
            // Undo any excess rise without extending the allowed step down.
            const double rise  = std::max(0.0, position.y - start.y);
            const auto   below = terrain.ground(position, rise + motion.maxStepHeight);
            if (below.kind == WalkerSupport::Walkable)
                position.y -= below.drop;
        }
        if (!recover(terrain, position, radius))
        {
            motion.path.clear();
            return std::nullopt;
        }
        recordPosition();
        motion.support = terrain.ground(position).kind;
        if (motion.support != WalkerSupport::Walkable && speedY < 0.0)
            motion.fallSpeed = static_cast<float>(fallSpeed);
        return glm::vec3(position);
    }
} // namespace gts::physics
