#pragma once

#include "GlmConfig.h"

namespace gts::physics
{
    struct GroundPlane
    {
        GroundPlane(float height, float bounce, float damping);

        [[nodiscard]] bool resolvePoint(glm::vec3& position, glm::vec3& velocity) const;

        const float height;
        const float bounce;
        const float damping;
    };
} // namespace gts::physics
