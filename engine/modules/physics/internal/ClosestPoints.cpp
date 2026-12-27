#include "ClosestPoints.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "ResolvedColliderShape.h"

namespace gts::physics
{
    ClosestPoints closestSegmentBox(const glm::dvec3& origin, const glm::dvec3& direction, const glm::dvec3& extent)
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

    bool independentAxes(double crossLength2, double lengthA2, double lengthB2)
    {
        return crossLength2 > DirectionTolerance * DirectionTolerance * lengthA2 * lengthB2;
    }

    glm::dvec3 projectedHalfBounds(const glm::dmat3& axes, const glm::dvec3& extent)
    {
        return glm::abs(axes[0]) * extent.x + glm::abs(axes[1]) * extent.y + glm::abs(axes[2]) * extent.z;
    }

    double projectedRadius(const OrientedBox& shape, const glm::dvec3& axis)
    {
        return glm::dot(shape.halfSize, glm::abs(glm::transpose(shape.axes) * axis));
    }

    glm::dvec2 closestSegmentParameters(const glm::dvec3& delta, const glm::dvec3& u, const glm::dvec3& v)
    {
        const double lengthA2    = glm::dot(u, u);
        const double lengthB2    = glm::dot(v, v);
        const double alongA      = glm::dot(delta, u);
        const double alongB      = glm::dot(delta, v);
        const double alignment   = glm::dot(u, v);
        const auto   normal      = glm::cross(u, v);
        const double determinant = glm::dot(normal, normal);

        // Parallel segments of different lengths can leave a tiny nonzero cross product.
        const bool crossing = independentAxes(determinant, lengthA2, lengthB2);

        // The two segment parameters run from -1 to 1. Reproject onto A after clamping B.
        double s = 0.0;
        if (crossing)
            s = std::clamp(glm::dot(glm::cross(delta, v), normal) / determinant, -1.0, 1.0);
        const double t = lengthB2 > 0.0 ? std::clamp((s * alignment - alongB) / lengthB2, -1.0, 1.0) : 0.0;
        if (lengthA2 > 0.0)
            s = std::clamp((alongA + t * alignment) / lengthA2, -1.0, 1.0);
        return {s, t};
    }

    ClosestPoints closestSegments(const glm::dvec3& delta, const glm::dvec3& u, const glm::dvec3& v)
    {
        const auto   parameters = closestSegmentParameters(delta, u, v);
        const double s          = parameters.x;
        const double t          = parameters.y;
        const auto separation = delta + t * v - s * u;
        return {s * u, delta + t * v, glm::dot(separation, separation)};
    }
} // namespace gts::physics
