#include "ColliderBasis.h"

#include <cmath>
#include <stdexcept>
#include <variant>

#include "ColliderShape.h"
#include "TransformComponent.h"

namespace gts::physics
{
    ColliderBasis::ColliderBasis(const ColliderShape& shape, const glm::mat4& world) : axes(world)
    {
        shape.validate();
        for (int i = 0; i < 4; ++i)
        {
            if (glm::any(glm::isnan(world[i])) || glm::any(glm::isinf(world[i])) ||
                world[i].w != (i == 3 ? 1.0f : 0.0f))
                throw std::invalid_argument("A collider needs a finite affine world transform");
        }

        const bool independentScale =
            std::holds_alternative<Box>(shape.geometry) || std::holds_alternative<TriangleMesh>(shape.geometry);
        // Only boxes can scale independently along local axes. Measure uniform scale
        // before applying local rotation so it cannot change the radius.
        // Static meshes now support independent scale under the same rules as boxes.
        const TransformComponent local{.rotation = shape.rotation};
        if (independentScale)
            axes *= glm::dmat3(local.getModelMatrix());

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

        if (independentScale)
        {
            // Closest points use the transpose as the inverse. Remove float rotation
            // roundoff after the shear check and preserve the handedness of mirrored boxes.
            axes[1]          = glm::normalize(axes[1] - axes[0] * glm::dot(axes[0], axes[1]));
            const auto third = glm::cross(axes[0], axes[1]);
            axes[2]          = glm::dot(third, axes[2]) < 0.0 ? -third : third;
            return;
        }

        if (std::abs(scale.x - scale.y) > tolerance * scale.y || std::abs(scale.z - scale.y) > tolerance * scale.y)
            throw std::invalid_argument("Sphere and capsule colliders require uniform scale");

        if (std::holds_alternative<Capsule>(shape.geometry))
            axes *= glm::dmat3(local.getModelMatrix());
    }
} // namespace gts::physics
