#include "MeshTriangle.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <variant>

#include "ClosestPoints.h"
#include "ColliderContact.h"
#include "MeshPlacement.h"
#include "ResolvedColliderShape.h"

namespace gts::physics
{
    MeshTriangle::MeshTriangle(const MeshPlacement& mesh, const glm::uvec3& indices)
    {
        for (int i = 0; i < 3; ++i)
            vertices[i] = mesh.vertex(indices[i]);
        normal = glm::normalize(glm::cross(vertices[1] - vertices[0], vertices[2] - vertices[0]));
    }

    // The component perpendicular to the plane drops out of the side tests.
    bool MeshTriangle::projectsInside(const glm::dvec3& point) const
    {
        for (int i = 0; i < 3; ++i)
        {
            const auto edge = vertices[(i + 1) % 3] - vertices[i];
            if (glm::dot(glm::cross(edge, point - vertices[i]), normal) < 0.0)
                return false;
        }
        return true;
    }

    bool MeshTriangle::overlaps(const ResolvedColliderShape& other, ColliderContact* contact) const
    {
        const auto*  box     = std::get_if<OrientedBox>(&other.geometry);
        const auto*  segment = std::get_if<RoundedSegment>(&other.geometry);
        const double radius  = segment ? segment->radius : 0.0;
        // Keep the primitive centred at zero. A rounded shape is its central
        // segment expanded by its radius after measuring the core distance.
        const std::array points{vertices[0] - other.center, vertices[1] - other.center, vertices[2] - other.center};
        double           depth = std::numeric_limits<double>::infinity();
        glm::dvec3       axisNormal(0);
        const auto       testAxis = [&](const glm::dvec3& axis)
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
                depth      = overlap;
                axisNormal = (forward <= backward ? axis : -axis) / length;
            }
        };
        testAxis(normal);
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
                testAxis(glm::cross(edge, normal));
                testAxis(glm::cross(edge, segment->halfAxis));
            }
        }

        // At minimum translation the cores touch. Compare vertex-face and
        // edge-edge pairs there, then restore the moving surface's original pose.
        const bool inside = depth >= 0.0;
        if (inside && !contact)
            return true;
        const auto    shift = inside ? depth * axisNormal : glm::dvec3(0);
        ClosestPoints closest;
        const auto    project = [&](const glm::dvec3& p)
        {
            const double height = glm::dot(p - points[0], normal);
            if (height * height < closest.distance2 && projectsInside(other.center + p))
                closest = {p - height * normal, p, height * height};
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
            axisNormal = (closest.b - closest.a) / gap;
        const double tolerance = (ContactScale - 1.0) * (box ? projectedRadius(*box, axisNormal) : radius);
        if (contact)
        {
            contact->pointA     = other.center + closest.a;
            contact->pointB     = other.center + closest.b - shift - radius * axisNormal;
            contact->normal     = axisNormal;
            contact->separation = separation;
        }
        return separation <= tolerance;
    }
} // namespace gts::physics
