#include "TriggerCrossing.h"

#include <cmath>
#include <stdexcept>
#include <variant>

#include "ClosestPoints.h"
#include "ColliderShape.h"
#include "ResolvedColliderShape.h"

namespace gts::physics
{
    TriggerCrossing
    queryTriggerCrossing(const ColliderShape& trigger, const glm::mat4& world, const std::span<const glm::dvec3> path)
    {
        if (trigger.role != ColliderRole::Trigger || !std::holds_alternative<Box>(trigger.geometry))
            throw std::invalid_argument("A directed crossing requires a box trigger");
        const ResolvedColliderShape shape(trigger, world);
        const auto&                 box     = std::get<OrientedBox>(shape.geometry);
        const auto                  toLocal = glm::transpose(box.axes);
        glm::dvec3                  previous{};
        bool                        first = true;
        for (const auto& point : path)
        {
            if (glm::any(glm::isnan(point)) || glm::any(glm::isinf(point)))
                throw std::invalid_argument("A trigger path requires finite points");
            const auto current = toLocal * (point - shape.center);
            // Assign the plane to one side so a segment ending there and the
            // next starting there cannot report the same crossing twice.
            if (!first && (previous.z < 0.0) != (current.z < 0.0))
            {
                const double t   = previous.z / (previous.z - current.z);
                const auto   hit = glm::mix(previous, current, t);
                if (std::abs(hit.x) <= box.halfSize.x * ContactScale &&
                    std::abs(hit.y) <= box.halfSize.y * ContactScale)
                    return current.z < 0.0 ? TriggerCrossing::NegativeZ : TriggerCrossing::PositiveZ;
            }
            first    = false;
            previous = current;
        }
        return TriggerCrossing::None;
    }
} // namespace gts::physics
