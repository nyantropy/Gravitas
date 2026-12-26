#include "ColliderShape.h"

#include <cmath>
#include <stdexcept>
#include <variant>

#include "ColliderBasis.h"

namespace gts::physics
{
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
