#include "MeshPlacement.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <variant>

#include "CapsuleSweep.h"
#include "ClosestPoints.h"
#include "ColliderContact.h"
#include "MeshTriangle.h"
#include "PhysicsRaycast.h"
#include "ResolvedColliderShape.h"
#include "TriangleMeshData.h"

namespace gts::physics
{
    namespace
    {
        // Visit the nearer child first. A better hit lowers the limit before the
        // second child is considered. Bounds are conservative, never a hit.
        template <class Distance, class Visit>
        bool traverse(const TriangleMeshData& mesh,
                      size_t                  index,
                      const double&           limit,
                      const Distance&         distance,
                      const Visit&            visit)
        {
            const auto& node = mesh.nodes[index];
            if (node.count)
            {
                for (size_t i = node.first; i < node.first + node.count; ++i)
                    if (visit(mesh.triangles[i]))
                        return true;
                return false;
            }
            size_t first = node.first, second = first + 1;
            double nearDistance = distance(mesh.nodes[first]), farDistance = distance(mesh.nodes[second]);
            if (nearDistance > farDistance)
            {
                std::swap(nearDistance, farDistance);
                std::swap(first, second);
            }
            return (nearDistance <= limit && traverse(mesh, first, limit, distance, visit)) ||
                   (farDistance <= limit && traverse(mesh, second, limit, distance, visit));
        }

        template <class Visit>
        void traversePath(const MeshPlacement&  mesh,
                          const glm::dvec3&     start,
                          const glm::dvec3&     direction,
                          const RoundedSegment* capsule,
                          const double&         limit,
                          const Visit&          visit)
        {
            const auto toLocal  = glm::transpose(mesh.axes);
            const auto local    = toLocal * (start - mesh.origin) / mesh.scale;
            const auto velocity = toLocal * direction / mesh.scale;
            glm::dvec3 extent(0.0);
            if (capsule)
                extent = (glm::abs(toLocal * capsule->halfAxis) + ContactScale * capsule->radius) / mesh.scale;

            const auto entry = [&](const TriangleMeshData::Node& node)
            {
                return rayBoundsEntry(
                           local, velocity, glm::dvec3(node.minimum) - extent, glm::dvec3(node.maximum) + extent)
                    .value_or(std::numeric_limits<double>::infinity());
            };
            if (entry(mesh.data->nodes.front()) <= limit)
                traverse(*mesh.data, 0, limit, entry, visit);
        }
    } // namespace

    glm::dvec3 MeshPlacement::vertex(uint32_t index) const
    {
        return origin + axes * (scale * glm::dvec3(data->vertices[index]));
    }

    std::optional<MeshRayHit>
    MeshPlacement::castRay(const glm::dvec3& start, const glm::dvec3& ray, double maxDistance) const
    {
        std::optional<MeshRayHit> result;
        glm::uvec3                closest{};
        double                    limit = maxDistance;
        const auto                visit = [&](const glm::uvec3& indices)
        {
            const MeshTriangle triangle(*this, indices);
            const double       alignment = glm::dot(ray, triangle.normal);
            if (std::abs(alignment) <= DirectionTolerance)
                return false;
            const double t = glm::dot(triangle.vertices[0] - start, triangle.normal) / alignment;
            if (t < 0.0 || t > maxDistance)
                return false;

            // Adjacent faces evaluate their shared edge with opposite signs. Projecting
            // two independently rounded plane intersections can instead reject both.
            for (int i = 0; i < 3; ++i)
            {
                const auto a = triangle.vertices[i] - start;
                const auto b = triangle.vertices[(i + 1) % 3] - start;
                if (glm::dot(ray, glm::cross(a, b)) * alignment < 0.0)
                    return false;
            }

            // Equal-distance hits must be independent of BVH partition and traversal order.
            if (result && t == maxDistance &&
                std::tie(indices.x, indices.y, indices.z) >= std::tie(closest.x, closest.y, closest.z))
                return false;
            closest     = indices;
            maxDistance = t;
            limit       = t + DirectionTolerance * std::max(1.0, t);
            result      = MeshRayHit{start + t * ray, alignment < 0.0 ? triangle.normal : -triangle.normal, t};
            return false;
        };
        traversePath(*this, start, ray, nullptr, limit, visit);
        return result;
    }

    bool MeshPlacement::sweep(CapsuleSweep& query) const
    {
        const auto& segment = std::get<RoundedSegment>(query.start.geometry);

        // A supporting plane is valid only for one triangle. A resting floor
        // must never hide a wall farther along the same mesh.
        bool       improved = false;
        const auto visit    = [&](const glm::uvec3& indices)
        {
            if (query.testTriangle(*this, indices))
                improved = true;
            return false;
        };
        traversePath(*this, query.start.center, query.displacement, &segment, query.fraction, visit);
        return improved;
    }

    bool MeshPlacement::overlaps(const ResolvedColliderShape& other, ColliderContact* contact) const
    {
        if (std::holds_alternative<MeshPlacement>(other.geometry))
            throw std::invalid_argument("Mesh-to-mesh contacts are unsupported");

        const auto local    = glm::transpose(axes) * (other.center - origin);
        const auto extent   = projectedHalfBounds(glm::transpose(axes), other.halfBounds);
        const auto distance = [&](const TriangleMeshData::Node& node)
        {
            const auto nearest = glm::clamp(local, scale * glm::dvec3(node.minimum), scale * glm::dvec3(node.maximum));
            return glm::length(glm::max(glm::abs(nearest - local) - extent, glm::dvec3(0)));
        };

        bool       hit   = false;
        double     best  = std::numeric_limits<double>::infinity();
        double     limit = contact ? best : 0.0;
        const auto visit = [&](const glm::uvec3& indices)
        {
            const MeshTriangle triangle(*this, indices);
            ColliderContact    candidate;
            if (triangle.overlaps(other, contact ? &candidate : nullptr))
            {
                hit = true;
                if (!contact)
                    return true;
            }
            if (contact && candidate.separation < best)
            {
                *contact = candidate;
                best     = candidate.separation;
                limit    = std::max(0.0, best);
            }
            return false;
        };
        if (distance(data->nodes.front()) <= limit && traverse(*data, 0, limit, distance, visit))
            return true;
        return hit;
    }
} // namespace gts::physics
