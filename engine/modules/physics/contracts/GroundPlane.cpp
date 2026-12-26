#include "GroundPlane.h"

#include <algorithm>
#include <cmath>

namespace gts::physics
{
    GroundPlane::GroundPlane(float height, float bounce, float damping)
        : height(height), bounce(std::max(0.0f, bounce)), damping(std::clamp(damping, 0.0f, 1.0f))
    {
    }

    bool GroundPlane::resolvePoint(glm::vec3& position, glm::vec3& velocity) const
    {
        if (position.y >= height)
            return false;

        position.y = height;
        velocity.x *= damping;
        velocity.y = std::abs(velocity.y) * bounce;
        velocity.z *= damping;
        return true;
    }
} // namespace gts::physics
