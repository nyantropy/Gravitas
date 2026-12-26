#include "KinematicWalking.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <variant>

#include "ClosestPoints.h"
#include "PhysicsWorld.h"
#include "ResolvedColliderShape.h"

namespace gts::physics
{
    // Project through the tangent plane without subtracting nearly
    // equal vectors on head-on impacts.
    static glm::dvec3 alongPlane(const glm::dvec3& vector, const glm::dvec3& normal)
    {
        return glm::cross(normal, glm::cross(vector, normal));
    }

    std::optional<glm::vec3> walkCapsule(const PhysicsWorld&          physics,
                                         Entity                       entity,
                                         const ResolvedColliderShape& capsule,
                                         const glm::vec3&             origin,
                                         const glm::dvec3&            displacement)
    {
        const auto& segment    = std::get<RoundedSegment>(capsule.geometry);
        const auto  horizontal = glm::dvec2(segment.halfAxis.x, segment.halfAxis.z);
        if (glm::length(horizontal) > 1e-5 * glm::length(segment.halfAxis))
            throw std::invalid_argument("A walker capsule must be upright");

        constexpr int maxSweeps = 12;
        constexpr int maxSlides = 6;
        int           slides    = 0;
        auto          moving    = capsule;
        auto          remaining = displacement;
        glm::dvec3    position(origin);
        glm::dvec3    previousNormal(0.0);
        for (int i = 0; i < maxSweeps; ++i)
        {
            moving.center  = capsule.center + (position - glm::dvec3(origin));
            const auto hit = physics.sweepCapsule(moving, remaining, entity);
            if (!hit)
            {
                if (remaining == glm::dvec3(0.0))
                    return glm::vec3(position);

                // Recheck the position the float transform will actually publish.
                position  = glm::vec3(position + remaining);
                remaining = glm::dvec3(0.0);
                continue;
            }

            const auto& normal = hit->normal;
            if (hit->penetrationDepth > 0.0)
            {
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
                position += std::min(distance, segment.radius) * direction;
                if (distance <= segment.radius)
                    previousNormal = normal;
                if (remaining == glm::dvec3(0.0))
                {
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
                continue;
            }

            position += hit->fraction * remaining;
            remaining *= 1.0 - hit->fraction;
            remaining = alongPlane(remaining, normal);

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

            if (++slides == maxSlides || glm::dot(remaining, displacement) <= 0.0)
                remaining = glm::dvec3(0.0);
            if (remaining == glm::dvec3(0.0))
                position = glm::vec3(position);
        }
        return std::nullopt;
    }
} // namespace gts::physics
