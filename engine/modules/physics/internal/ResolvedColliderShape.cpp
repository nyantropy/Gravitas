#include "ResolvedColliderShape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <variant>

#include "TransformComponent.h"

namespace gts::physics
{
    // World transforms are floats. Allow half a float epsilon on projected extents
    // so roundoff at tangency is treated consistently in both phases.
    static constexpr double ContactScale = 1.0 + 0.5 * std::numeric_limits<float>::epsilon();

    ResolvedColliderShape::ResolvedColliderShape(const ColliderShape& shape, const glm::mat4& world) : role(shape.role)
    {
        shape.validate();
        for (int i = 0; i < 4; ++i)
        {
            if (glm::any(glm::isnan(world[i])) || glm::any(glm::isinf(world[i])) ||
                world[i].w != (i == 3 ? 1.0f : 0.0f))
                throw std::invalid_argument("A collider needs a finite affine world transform");
        }

        const auto* box     = std::get_if<Box>(&shape.geometry);
        const auto* capsule = std::get_if<Capsule>(&shape.geometry);
        center              = glm::dmat3(world) * glm::dvec3(shape.position) + glm::dvec3(world[3]);

        // Only boxes can scale independently along local axes. Measure uniform scale
        // before applying local rotation so it cannot change the radius.
        const TransformComponent local{.rotation = shape.rotation};
        glm::dmat3               axes(world);
        if (box)
            axes *= glm::dmat3(local.getModelMatrix());

        glm::dvec3 scale;
        for (int i = 0; i < 3; ++i)
        {
            scale[i] = glm::length(axes[i]);
            if (scale[i] == 0.0)
                throw std::invalid_argument("Collider scale cannot be zero");
            axes[i] /= scale[i];
        }

        // Test the composed basis. Even locally valid rotations can shear under a scaled parent.
        constexpr double tolerance = 1.0e-5;
        if (std::abs(glm::dot(axes[0], axes[1])) > tolerance || std::abs(glm::dot(axes[0], axes[2])) > tolerance ||
            std::abs(glm::dot(axes[1], axes[2])) > tolerance)
            throw std::invalid_argument("Collider transform contains shear");

        if (box)
        {
            const auto halfSize = glm::dvec3(box->size) * scale * 0.5;
            geometry            = OrientedBox{axes, halfSize};
            halfBounds          = ContactScale * (glm::abs(axes[0]) * halfSize.x + glm::abs(axes[1]) * halfSize.y +
                                                  glm::abs(axes[2]) * halfSize.z);
            return;
        }

        if (std::abs(scale.x - scale.y) > tolerance * scale.y || std::abs(scale.z - scale.y) > tolerance * scale.y)
            throw std::invalid_argument("Sphere and capsule colliders require uniform scale");
        const double radius = (capsule ? capsule->radius : std::get<Sphere>(shape.geometry).radius) * scale.y;
        glm::dvec3   halfAxis(0);
        if (capsule)
        {
            const auto direction = glm::normalize(axes * glm::dvec3(local.getModelMatrix()[1]));
            halfAxis             = direction * (0.5 * capsule->height * scale.y - radius);
        }
        geometry   = RoundedSegment{halfAxis, radius};
        halfBounds = glm::abs(halfAxis) + ContactScale * radius;
    }

    bool ResolvedColliderShape::overlaps(const ResolvedColliderShape& other) const
    {
        const auto* box      = std::get_if<OrientedBox>(&geometry);
        const auto* otherBox = std::get_if<OrientedBox>(&other.geometry);
        const auto  delta    = other.center - center;

        if (box && otherBox)
        {
            // The six face normals and nine edge cross products are the separating axes.
            const auto projectedRadius = [](const OrientedBox& shape, const glm::dvec3& axis)
            {
                return ContactScale * glm::dot(shape.halfSize, glm::abs(glm::transpose(shape.axes) * axis));
            };
            const auto separated = [&](const glm::dvec3& axis)
            {
                return std::abs(glm::dot(delta, axis)) > projectedRadius(*box, axis) + projectedRadius(*otherBox, axis);
            };
            for (int i = 0; i < 3; ++i)
            {
                if (separated(box->axes[i]) || separated(otherBox->axes[i]))
                    return false;
                for (int j = 0; j < 3; ++j)
                    if (separated(glm::cross(box->axes[i], otherBox->axes[j])))
                        return false;
            }
            return true;
        }

        if (!box && !otherBox)
        {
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

            // The two segment parameters run from -1 to 1. Reproject onto A after clamping B.
            double s = 0.0;
            if (determinant > 0.0)
                s = std::clamp(glm::dot(glm::cross(delta, v), normal) / determinant, -1.0, 1.0);
            const double t = lengthB2 > 0.0 ? std::clamp((s * alignment - alongB) / lengthB2, -1.0, 1.0) : 0.0;
            if (lengthA2 > 0.0)
                s = std::clamp((alongA + t * alignment) / lengthA2, -1.0, 1.0);
            const auto   separation = delta + t * v - s * u;
            const double radius     = ContactScale * (a.radius + b.radius);
            return glm::dot(separation, separation) <= radius * radius;
        }

        const auto&  bounds    = box ? *box : *otherBox;
        const auto&  segment   = std::get<RoundedSegment>(box ? other.geometry : geometry);
        const auto   toLocal   = glm::transpose(bounds.axes);
        const auto   origin    = toLocal * (box ? delta : -delta);
        const auto   direction = toLocal * segment.halfAxis;
        const auto   extent    = ContactScale * bounds.halfSize;
        const double radius    = ContactScale * segment.radius;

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
            const auto   separation = offset + (closest - middle) * slope;
            if (glm::dot(separation, separation) <= radius * radius)
                return true;
        }
        return false;
    }
} // namespace gts::physics
