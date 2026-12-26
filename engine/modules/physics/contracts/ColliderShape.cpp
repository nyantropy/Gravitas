#include "ColliderShape.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <variant>

#include "ColliderBasis.h"
#include "TransformComponent.h"

namespace gts::physics
{
    TransformComponent ColliderShape::localBoundsTransform() const
    {
        TransformComponent bounds{.position = position, .rotation = rotation};
        if (const auto* box = std::get_if<Box>(&geometry))
            bounds.scale = box->size;
        else if (const auto* sphere = std::get_if<Sphere>(&geometry))
            bounds.scale = glm::vec3(2 * sphere->radius);
        else if (const auto* capsule = std::get_if<Capsule>(&geometry))
            bounds.scale = {2 * capsule->radius, capsule->height, 2 * capsule->radius};
        return bounds;
    }

    void ColliderShape::resizeAxis(int axis, float length)
    {
        if (axis < 0 || axis >= 3)
            throw std::invalid_argument("Invalid collider axis");

        if (std::holds_alternative<TriangleMesh>(geometry))
            throw std::invalid_argument("Scale the owning placement to resize a triangle mesh");

        auto resized = *this;
        if (auto* box = std::get_if<Box>(&resized.geometry))
            box->size[axis] = length;
        else if (auto* sphere = std::get_if<Sphere>(&resized.geometry))
            sphere->radius = length * 0.5f;
        else
        {
            auto& capsule = std::get<Capsule>(resized.geometry);
            if (axis == 1)
                capsule.height = length;
            else
                capsule.radius = length * 0.5f;
        }
        resized.validate();
        *this = resized;
    }

    void ColliderShape::fitToBounds(const glm::vec3& minimum, const glm::vec3& maximum)
    {
        const auto size = maximum - minimum;
        if (glm::any(glm::isnan(size)) || glm::any(glm::isinf(size)) || glm::any(glm::lessThan(size, glm::vec3(0))))
            throw std::invalid_argument("Fitting requires finite, ordered bounds");

        if (std::holds_alternative<TriangleMesh>(geometry))
            throw std::invalid_argument("Triangle meshes retain their authored dimensions");

        ColliderShape fitted;
        fitted.role = role;
        for (int axis = 0; axis < 3; ++axis)
            fitted.position[axis] = std::midpoint(minimum[axis], maximum[axis]);

        if (std::holds_alternative<Box>(geometry))
            fitted.geometry = Box{size};
        else if (std::holds_alternative<Sphere>(geometry))
            fitted.geometry = Sphere{0.5f * std::max({size.x, size.y, size.z})};
        else
        {
            const float diameter = std::max(size.x, size.z);
            fitted.geometry      = Capsule{0.5f * diameter, std::max(size.y, diameter)};
        }
        fitted.validate();
        *this = fitted;
    }

    void ColliderShape::validate() const
    {
        const auto finite = [](const glm::vec3& value)
        {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        };
        if (role != ColliderRole::Solid && role != ColliderRole::Trigger)
            throw std::invalid_argument("Invalid collider role");
        if (!finite(position) || !finite(rotation))
            throw std::invalid_argument("Collider position and rotation must be finite");

        if (const auto* box = std::get_if<Box>(&geometry))
        {
            if (!finite(box->size) || glm::any(glm::lessThanEqual(box->size, glm::vec3(0))))
                throw std::invalid_argument("Box dimensions must be finite and positive");
            return;
        }

        if (std::holds_alternative<TriangleMesh>(geometry))
            return;

        const auto* capsule = std::get_if<Capsule>(&geometry);
        const float radius  = capsule ? capsule->radius : std::get<Sphere>(geometry).radius;
        if (!std::isfinite(radius) || radius <= 0.0f)
            throw std::invalid_argument("Collider radius must be finite and positive");
        if (capsule && (!std::isfinite(capsule->height) || capsule->height < 2.0f * radius))
            throw std::invalid_argument("Capsule height must be finite and at least twice its radius");
    }

    void ColliderShape::validatePlacement(const glm::mat4& world) const
    {
        ColliderBasis{*this, world};
    }
} // namespace gts::physics
