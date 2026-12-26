#include "ResolvedColliderShape.h"

#include <algorithm>
#include <stdexcept>
#include <cmath>
#include <limits>
#include <variant>

#include "ClosestPoints.h"
#include "TriangleMeshData.h"
#include "ColliderBasis.h"
#include "ColliderContact.h"

namespace gts::physics
{
    ResolvedColliderShape::ResolvedColliderShape(const ColliderShape& shape, const glm::mat4& world) : role(shape.role)
    {
        const auto [axes, scale] = ColliderBasis(shape, world);
        center                   = glm::dmat3(world) * glm::dvec3(shape.position) + glm::dvec3(world[3]);

        if (const auto* mesh = std::get_if<TriangleMesh>(&shape.geometry))
        {
            if (!mesh->data)
                throw std::invalid_argument("Mesh collider requires bound geometry");
            geometry            = MeshPlacement{mesh->data, center, axes, scale};
            const auto& root    = mesh->data->nodes.front();
            const auto  minimum = glm::dvec3(root.minimum) * scale;
            const auto  maximum = glm::dvec3(root.maximum) * scale;
            center += axes * (0.5 * (minimum + maximum));
            const auto extent = 0.5 * (maximum - minimum);
            halfBounds        = ContactScale * projectedHalfBounds(axes, extent);
            return;
        }

        if (const auto* box = std::get_if<Box>(&shape.geometry))
        {
            const auto halfSize = glm::dvec3(box->size) * scale * 0.5;
            geometry            = OrientedBox{axes, halfSize};
            halfBounds          = ContactScale * projectedHalfBounds(axes, halfSize);
            return;
        }

        const auto*  capsule = std::get_if<Capsule>(&shape.geometry);
        const double radius  = (capsule ? capsule->radius : std::get<Sphere>(shape.geometry).radius) * scale.y;
        glm::dvec3   halfAxis(0);
        if (capsule)
        {
            const auto direction = glm::normalize(axes[1]);
            halfAxis             = direction * (0.5 * capsule->height * scale.y - radius);
        }
        geometry   = RoundedSegment{halfAxis, radius};
        halfBounds = glm::abs(halfAxis) + ContactScale * radius;
    }

    // A closest pair on disjoint or just touching boxes includes an edge of at least one box.
    static ClosestPoints closestBoxEdges(const OrientedBox& box, const OrientedBox& edges, const glm::dvec3& delta)
    {
        const auto    toLocal = glm::transpose(box.axes);
        const auto    center  = toLocal * delta;
        const auto    axes    = toLocal * edges.axes;
        ClosestPoints best;
        for (int i = 0; i < 3; ++i)
        {
            const int  j         = (i + 1) % 3;
            const int  k         = (i + 2) % 3;
            const auto direction = axes[i] * edges.halfSize[i];
            for (const double y : {-edges.halfSize[j], edges.halfSize[j]})
            {
                for (const double z : {-edges.halfSize[k], edges.halfSize[k]})
                {
                    const auto origin = center + axes[j] * y + axes[k] * z;
                    const auto pair   = closestSegmentBox(origin, direction, box.halfSize);
                    if (pair.distance2 < best.distance2)
                        best = pair;
                }
            }
        }
        return {box.axes * best.a, box.axes * best.b, best.distance2};
    }

    static bool overlapsBox(const OrientedBox&           box,
                            const glm::dvec3&            center,
                            const ResolvedColliderShape& other,
                            ColliderContact*             contact)
    {
        const auto delta = other.center - center;
        double     depth = std::numeric_limits<double>::infinity();
        glm::dvec3 normal(0.0);

        const auto testAxis = [&](const glm::dvec3& axis, double otherRadius)
        {
            const double projected = glm::dot(delta, axis);
            const double reach     = projectedRadius(box, axis) + otherRadius;
            if (std::abs(projected) > ContactScale * reach)
                return false;
            if (!contact)
                return true;

            const double length = glm::length(axis);
            if (length == 0.0)
                return true;

            const double overlap = (reach - std::abs(projected)) / length;
            if (overlap < depth)
            {
                depth  = overlap;
                normal = (projected < 0.0 ? -axis : axis) / length;
            }
            return true;
        };

        if (const auto* segment = std::get_if<RoundedSegment>(&other.geometry))
        {
            const auto   toLocal   = glm::transpose(box.axes);
            const auto   origin    = toLocal * delta;
            const auto   direction = toLocal * segment->halfAxis;
            const auto   closest   = closestSegmentBox(origin, direction, box.halfSize);
            const double limit     = segment->radius * ContactScale;
            const double margin    = limit + (ContactScale - 1.0) * glm::length(box.halfSize);
            // Only a near miss can be inside the float tolerance of an enlarged box.
            const bool hit =
                closest.distance2 <= limit * limit ||
                (closest.distance2 <= margin * margin &&
                 closestSegmentBox(origin, direction, ContactScale * box.halfSize).distance2 <= limit * limit);
            if (!contact)
                return hit;

            const double distance = std::sqrt(closest.distance2);
            if (distance > DirectionTolerance * (glm::length(origin) + glm::length(direction)))
            {
                normal              = box.axes * ((closest.b - closest.a) / distance);
                contact->pointA     = center + box.axes * closest.a;
                contact->pointB     = center + box.axes * closest.b - normal * segment->radius;
                contact->normal     = normal;
                contact->separation = distance - segment->radius;
                return hit;
            }

            // The centre line intersects the box. Find the shortest translation to
            // bring it to the surface, then add the radius along the same normal.
            for (int i = 0; i < 3; ++i)
            {
                testAxis(box.axes[i], std::abs(direction[i]));
                const auto axis = glm::cross(box.axes[i], segment->halfAxis);
                testAxis(axis, std::abs(glm::dot(axis, segment->halfAxis)));
            }
            const auto shift    = normal * depth;
            const auto pair     = closestSegmentBox(origin + toLocal * shift, direction, box.halfSize);
            contact->pointA     = center + box.axes * pair.a;
            contact->pointB     = center + box.axes * pair.b - shift - segment->radius * normal;
            contact->normal     = normal;
            contact->separation = -(depth + segment->radius);
            return hit;
        }

        const auto& second = std::get<OrientedBox>(other.geometry);
        // The six face normals and nine edge cross products are the separating axes.
        bool hit = true;
        for (int i = 0; i < 3 && hit; ++i)
        {
            hit = testAxis(box.axes[i], projectedRadius(second, box.axes[i])) &&
                  testAxis(second.axes[i], second.halfSize[i]);
            for (int j = 0; j < 3 && hit; ++j)
            {
                const auto axis = glm::cross(box.axes[i], second.axes[j]);
                hit             = testAxis(axis, projectedRadius(second, axis));
            }
        }
        if (!contact)
            return hit;

        // At minimum translation the shapes touch. Map the second point back to its original pose.
        const auto shift      = hit ? normal * depth : glm::dvec3(0.0);
        const auto offset     = delta + shift;
        const auto forward    = closestBoxEdges(box, second, offset);
        const auto reverse    = closestBoxEdges(second, box, -offset);
        const bool useForward = forward.distance2 <= reverse.distance2;
        const auto a          = useForward ? forward.a : offset + reverse.b;
        const auto b          = useForward ? forward.b : offset + reverse.a;
        contact->pointA       = center + a;
        contact->pointB       = center + b - shift;
        contact->normal       = hit ? normal : glm::normalize(b - a);
        contact->separation   = hit ? -depth : glm::length(b - a);
        return hit;
    }

    bool ResolvedColliderShape::overlaps(const ResolvedColliderShape& other, ColliderContact* contact) const
    {
        const auto reverse = [&](bool hit)
        {
            if (contact)
            {
                std::swap(contact->pointA, contact->pointB);
                contact->normal = -contact->normal;
            }
            return hit;
        };
        if (const auto* mesh = std::get_if<MeshPlacement>(&geometry))
            return mesh->overlaps(other, contact);
        if (const auto* mesh = std::get_if<MeshPlacement>(&other.geometry))
            return reverse(mesh->overlaps(*this, contact));
        if (const auto* box = std::get_if<OrientedBox>(&geometry))
            return overlapsBox(*box, center, other, contact);
        if (const auto* box = std::get_if<OrientedBox>(&other.geometry))
            return reverse(overlapsBox(*box, other.center, *this, contact));

        const auto   delta     = other.center - center;
        const auto&  a         = std::get<RoundedSegment>(geometry);
        const auto&  b         = std::get<RoundedSegment>(other.geometry);
        const auto&  u         = a.halfAxis;
        const auto&  v         = b.halfAxis;
        const auto   closest   = closestSegments(delta, u, v);
        const double radius    = a.radius + b.radius;
        const double limit     = ContactScale * radius;
        const double distance2 = closest.distance2;
        const bool   hit       = distance2 <= limit * limit;
        if (!contact)
            return hit;

        const double distance = std::sqrt(distance2);
        const double lengthA2 = glm::dot(u, u);
        const double lengthB2 = glm::dot(v, v);
        const auto   normal   = glm::cross(u, v);
        glm::dvec3   direction;
        if (distance > DirectionTolerance * (glm::length(delta) + glm::length(u) + glm::length(v)))
            direction = (closest.b - closest.a) / distance;
        else if (independentAxes(glm::dot(normal, normal), lengthA2, lengthB2))
            direction = glm::normalize(normal);
        else if (lengthA2 + lengthB2 > 0.0)
        {
            // Coincident parallel centre lines need a perpendicular escape direction.
            const auto& axis  = lengthA2 > lengthB2 ? u : v;
            const auto  basis = std::abs(axis.x) < std::abs(axis.y) ? glm::dvec3(1, 0, 0) : glm::dvec3(0, 1, 0);
            direction         = glm::normalize(glm::cross(axis, basis));
        }
        else
            direction = {1, 0, 0};

        contact->normal     = direction;
        contact->pointA     = center + closest.a + direction * a.radius;
        contact->pointB     = center + closest.b - direction * b.radius;
        contact->separation = distance - radius;
        return hit;
    }
} // namespace gts::physics
