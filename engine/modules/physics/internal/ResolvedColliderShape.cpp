#include "ResolvedColliderShape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <variant>

#include "ColliderBasis.h"
#include "ColliderContact.h"

namespace gts::physics
{
    // World transforms are floats. Allow half a float epsilon on projected extents
    // so roundoff at tangency is treated consistently in both phases.
    static constexpr double ContactScale = 1.0 + 0.5 * std::numeric_limits<float>::epsilon();

    // Only collapse directions indistinguishable from zero in the double-precision geometry.
    static constexpr double DirectionTolerance = 8.0 * std::numeric_limits<double>::epsilon();

    ResolvedColliderShape::ResolvedColliderShape(const ColliderShape& shape, const glm::mat4& world) : role(shape.role)
    {
        const auto [axes, scale] = ColliderBasis(shape, world);
        center                   = glm::dmat3(world) * glm::dvec3(shape.position) + glm::dvec3(world[3]);

        if (const auto* box = std::get_if<Box>(&shape.geometry))
        {
            const auto halfSize = glm::dvec3(box->size) * scale * 0.5;
            geometry            = OrientedBox{axes, halfSize};
            halfBounds          = ContactScale * (glm::abs(axes[0]) * halfSize.x + glm::abs(axes[1]) * halfSize.y +
                                                  glm::abs(axes[2]) * halfSize.z);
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

    struct ClosestPoints
    {
        glm::dvec3 a{0.0};
        glm::dvec3 b{0.0};
        double     distance2 = std::numeric_limits<double>::infinity();
    };

    static ClosestPoints
    closestSegmentBox(const glm::dvec3& origin, const glm::dvec3& direction, const glm::dvec3& extent)
    {
        ClosestPoints best;
        // Between crossings of the six face planes, squared distance to the box is quadratic.
        // Minimize each piece to distinguish a rounded corner from an expanded box.
        std::array<double, 8> cuts;
        cuts.fill(1.0);
        cuts.front()      = -1.0;
        std::size_t count = 2;
        for (int axis = 0; axis < 3; ++axis)
        {
            if (direction[axis] == 0.0)
                continue;
            for (const double plane : {-extent[axis], extent[axis]})
            {
                const double t = (plane - origin[axis]) / direction[axis];
                if (t > -1.0 && t < 1.0)
                    cuts[count++] = t;
            }
        }
        if (count > 2)
            std::ranges::sort(cuts);
        for (std::size_t i = 1; i < count; ++i)
        {
            const double middle = (cuts[i - 1] + cuts[i]) * 0.5;
            const auto   sample = origin + middle * direction;
            const auto   offset = sample - glm::clamp(sample, -extent, extent);
            glm::dvec3   slope(0.0);
            for (int axis = 0; axis < 3; ++axis)
                if (offset[axis] != 0.0)
                    slope[axis] = direction[axis];
            const double speed2     = glm::dot(slope, slope);
            const double minimum    = speed2 > 0.0 ? middle - glm::dot(offset, slope) / speed2 : middle;
            const double closest    = std::clamp(minimum, cuts[i - 1], cuts[i]);
            const auto   point      = origin + closest * direction;
            const auto   onBox      = glm::clamp(point, -extent, extent);
            const auto   separation = point - onBox;
            const double distance2  = glm::dot(separation, separation);
            if (distance2 < best.distance2)
                best = {onBox, point, distance2};
            if (distance2 == 0.0)
                break;
        }
        return best;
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

    static double projectedRadius(const OrientedBox& shape, const glm::dvec3& axis)
    {
        return glm::dot(shape.halfSize, glm::abs(glm::transpose(shape.axes) * axis));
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
        if (const auto* box = std::get_if<OrientedBox>(&geometry))
            return overlapsBox(*box, center, other, contact);
        if (const auto* box = std::get_if<OrientedBox>(&other.geometry))
        {
            const bool hit = overlapsBox(*box, other.center, *this, contact);
            if (contact)
            {
                std::swap(contact->pointA, contact->pointB);
                contact->normal = -contact->normal;
            }
            return hit;
        }

        const auto   delta       = other.center - center;
        const auto&  a           = std::get<RoundedSegment>(geometry);
        const auto&  b           = std::get<RoundedSegment>(other.geometry);
        const auto&  u           = a.halfAxis;
        const auto&  v           = b.halfAxis;
        const double lengthA2    = glm::dot(u, u);
        const double lengthB2    = glm::dot(v, v);
        const double alongA      = glm::dot(delta, u);
        const double alongB      = glm::dot(delta, v);
        const double alignment   = glm::dot(u, v);
        const auto   normal      = glm::cross(u, v);
        const double determinant = glm::dot(normal, normal);

        // Parallel segments of different lengths can leave a tiny nonzero cross product.
        const bool crossing = determinant > DirectionTolerance * DirectionTolerance * lengthA2 * lengthB2;

        // The two segment parameters run from -1 to 1. Reproject onto A after clamping B.
        double s = 0.0;
        if (crossing)
            s = std::clamp(glm::dot(glm::cross(delta, v), normal) / determinant, -1.0, 1.0);
        const double t = lengthB2 > 0.0 ? std::clamp((s * alignment - alongB) / lengthB2, -1.0, 1.0) : 0.0;
        if (lengthA2 > 0.0)
            s = std::clamp((alongA + t * alignment) / lengthA2, -1.0, 1.0);
        const auto   separation = delta + t * v - s * u;
        const double radius     = a.radius + b.radius;
        const double limit      = ContactScale * radius;
        const double distance2  = glm::dot(separation, separation);
        const bool   hit        = distance2 <= limit * limit;
        if (!contact)
            return hit;

        const double distance = std::sqrt(distance2);
        glm::dvec3   direction;
        if (distance > DirectionTolerance * (glm::length(delta) + glm::length(u) + glm::length(v)))
            direction = separation / distance;
        else if (crossing)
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
        contact->pointA     = center + s * u + direction * a.radius;
        contact->pointB     = other.center + t * v - direction * b.radius;
        contact->separation = distance - radius;
        return hit;
    }
} // namespace gts::physics
