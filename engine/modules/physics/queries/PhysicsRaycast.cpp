#include "PhysicsRaycast.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <variant>

#include "ResolvedColliderShape.h"

namespace gts::physics
{
    std::optional<double> rayBoundsEntry(const glm::dvec3& origin,
                                         const glm::dvec3& direction,
                                         const glm::dvec3& minimum,
                                         const glm::dvec3& maximum)
    {
        double enter = 0.0;
        double exit  = std::numeric_limits<double>::infinity();
        for (int i = 0; i < 3; ++i)
        {
            if (direction[i] == 0.0)
            {
                if (origin[i] < minimum[i] || origin[i] > maximum[i])
                    return std::nullopt;
                continue;
            }
            const double a = (minimum[i] - origin[i]) / direction[i];
            const double b = (maximum[i] - origin[i]) / direction[i];
            enter          = std::max(enter, std::min(a, b));
            exit           = std::min(exit, std::max(a, b));
            if (enter > exit)
                return std::nullopt;
        }
        return enter;
    }

    std::optional<MeshRayHit> raycastTriangleMesh(const ColliderShape& shape,
                                                  const glm::mat4&     world,
                                                  const glm::dvec3&    origin,
                                                  const glm::dvec3&    direction,
                                                  double               maxDistance)
    {
        const ResolvedColliderShape resolved(shape, world);
        const auto*                 mesh   = std::get_if<MeshPlacement>(&resolved.geometry);
        const double                length = glm::length(direction);
        if (!mesh || !std::isfinite(length) || length == 0.0 || !std::isfinite(maxDistance) || maxDistance < 0.0 ||
            glm::any(glm::isnan(origin)) || glm::any(glm::isinf(origin)))
            throw std::invalid_argument(
                "Mesh ray requires a mesh, finite origin, nonzero direction and finite nonnegative range");

        return mesh->castRay(origin, direction / length, maxDistance);
    }
} // namespace gts::physics
