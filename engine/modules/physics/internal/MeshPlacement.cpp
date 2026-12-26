#include "MeshPlacement.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>
#include <variant>

#include "ClosestPoints.h"
#include "ColliderContact.h"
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

        struct Triangle
        {
            std::array<glm::dvec3, 3> points;
            glm::dvec3                normal;

            Triangle(const MeshPlacement& mesh, const glm::uvec3& indices, const glm::dvec3& origin)
            {
                for (int i = 0; i < 3; ++i)
                    points[i] = mesh.vertex(indices[i]) - origin;
                normal = glm::normalize(glm::cross(points[1] - points[0], points[2] - points[0]));
            }

            // The component perpendicular to the plane drops out of the side tests.
            bool projectsInside(const glm::dvec3& point) const
            {
                for (int i = 0; i < 3; ++i)
                {
                    const auto edge = points[(i + 1) % 3] - points[i];
                    if (glm::dot(glm::cross(edge, point - points[i]), normal) < 0.0)
                        return false;
                }
                return true;
            }
        };
    } // namespace

    glm::dvec3 MeshPlacement::vertex(uint32_t index) const
    {
        return origin + axes * (scale * glm::dvec3(data->vertices[index]));
    }

    std::optional<MeshRayHit>
    MeshPlacement::castRay(const glm::dvec3& start, const glm::dvec3& ray, double maxDistance) const
    {
        const auto local    = glm::transpose(axes) * (start - origin) / scale;
        const auto velocity = glm::transpose(axes) * ray / scale;
        const auto distance = [&](const TriangleMeshData::Node& node)
        {
            return rayBoundsEntry(local, velocity, node.minimum, node.maximum)
                .value_or(std::numeric_limits<double>::infinity());
        };
        std::optional<MeshRayHit> result;
        const auto                visit = [&](const glm::uvec3& indices)
        {
            const Triangle triangle(*this, indices, start);
            const double   alignment = glm::dot(ray, triangle.normal);
            if (std::abs(alignment) <= DirectionTolerance)
                return false;
            const double t = glm::dot(triangle.points[0], triangle.normal) / alignment;
            if (t < 0.0 || t > maxDistance || !triangle.projectsInside(t * ray))
                return false;
            maxDistance = t;
            result      = MeshRayHit{start + t * ray, alignment < 0.0 ? triangle.normal : -triangle.normal, t};
            return t == 0.0;
        };
        if (distance(data->nodes.front()) <= maxDistance)
            traverse(*data, 0, maxDistance, distance, visit);
        return result;
    }

    bool MeshPlacement::overlaps(const ResolvedColliderShape& other, ColliderContact* contact) const
    {
        const auto* box     = std::get_if<OrientedBox>(&other.geometry);
        const auto* segment = std::get_if<RoundedSegment>(&other.geometry);
        if (!box && !segment)
            throw std::invalid_argument("Mesh-to-mesh contacts are unsupported");

        const auto local    = glm::transpose(axes) * (other.center - origin);
        const auto extent   = projectedHalfBounds(glm::transpose(axes), other.halfBounds);
        const auto distance = [&](const TriangleMeshData::Node& node)
        {
            const auto nearest = glm::clamp(local, scale * glm::dvec3(node.minimum), scale * glm::dvec3(node.maximum));
            return glm::length(glm::max(glm::abs(nearest - local) - extent, glm::dvec3(0)));
        };

        const double radius = segment ? segment->radius : 0.0;
        double       best   = std::numeric_limits<double>::infinity();
        double       limit  = contact ? best : 0.0;
        bool         hit    = false;
        const auto   visit  = [&](const glm::uvec3& indices)
        {
            // Keep the primitive centred at zero. A rounded shape is its central
            // segment expanded by its radius after measuring the core distance.
            const Triangle triangle(*this, indices, other.center);
            const auto&    points = triangle.points;
            double         depth  = std::numeric_limits<double>::infinity();
            glm::dvec3     normal(0);
            const auto     testAxis = [&](const glm::dvec3& axis)
            {
                const double length = glm::length(axis);
                if (length == 0.0)
                    return;
                const double reach    = box ? projectedRadius(*box, axis) : std::abs(glm::dot(segment->halfAxis, axis));
                const double x        = glm::dot(points[0], axis);
                const double y        = glm::dot(points[1], axis);
                const double z        = glm::dot(points[2], axis);
                const double forward  = reach + std::max({x, y, z});
                const double backward = reach - std::min({x, y, z});
                const double overlap  = std::min(forward, backward) / length;
                if (overlap < depth)
                {
                    depth  = overlap;
                    normal = (forward <= backward ? axis : -axis) / length;
                }
            };
            testAxis(triangle.normal);
            for (int i = 0; i < 3 && depth >= 0.0; ++i)
            {
                const auto edge = points[(i + 1) % 3] - points[i];
                if (box)
                {
                    testAxis(box->axes[i]);
                    for (int j = 0; j < 3; ++j)
                        testAxis(glm::cross(edge, box->axes[j]));
                }
                else
                {
                    // For a point or coplanar segment, edge cross products alone
                    // cannot separate a miss beyond the boundary of the face.
                    testAxis(glm::cross(edge, triangle.normal));
                    testAxis(glm::cross(edge, segment->halfAxis));
                }
            }

            // At minimum translation the cores touch. Compare vertex-face and
            // edge-edge pairs there, then restore the moving surface's original pose.
            const bool inside = depth >= 0.0;
            if (inside && !contact)
                return true;
            const auto    shift = inside ? depth * normal : glm::dvec3(0);
            ClosestPoints closest;
            const auto    project = [&](const glm::dvec3& p)
            {
                const double height = glm::dot(p - points[0], triangle.normal);
                if (height * height < closest.distance2 && triangle.projectsInside(p))
                    closest = {p - height * triangle.normal, p, height * height};
            };
            if (segment)
            {
                project(shift + segment->halfAxis);
                project(shift - segment->halfAxis);
            }
            else
            {
                for (double x : {-box->halfSize.x, box->halfSize.x})
                    for (double y : {-box->halfSize.y, box->halfSize.y})
                        for (double z : {-box->halfSize.z, box->halfSize.z})
                            project(shift + box->axes * glm::dvec3(x, y, z));
            }
            for (int i = 0; i < 3; ++i)
            {
                const auto edge   = (points[(i + 1) % 3] - points[i]) * 0.5;
                const auto middle = points[i] + edge;
                if (segment)
                {
                    const auto pair = closestSegments(shift - middle, edge, segment->halfAxis);
                    if (pair.distance2 < closest.distance2)
                        closest = {middle + pair.a, middle + pair.b, pair.distance2};
                }
                else
                {
                    const auto inverse = glm::transpose(box->axes);
                    const auto pair    = closestSegmentBox(inverse * (middle - shift), inverse * edge, box->halfSize);
                    if (pair.distance2 < closest.distance2)
                        closest = {shift + box->axes * pair.b, shift + box->axes * pair.a, pair.distance2};
                }
            }
            const double gap        = std::sqrt(closest.distance2);
            const double separation = (inside ? -depth : gap) - radius;
            if (!inside && gap > 0.0)
                normal = (closest.b - closest.a) / gap;
            const double tolerance = (ContactScale - 1.0) * (box ? projectedRadius(*box, normal) : radius);
            if (separation <= tolerance)
            {
                hit = true;
                if (!contact)
                    return true;
            }
            if (contact && separation < best)
            {
                best                = separation;
                limit               = std::max(0.0, best);
                contact->pointA     = other.center + closest.a;
                contact->pointB     = other.center + closest.b - shift - radius * normal;
                contact->normal     = normal;
                contact->separation = best;
            }
            return false;
        };
        if (distance(data->nodes.front()) <= limit && traverse(*data, 0, limit, distance, visit))
            return true;
        return hit;
    }
} // namespace gts::physics
