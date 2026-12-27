#pragma once

#include "GlmConfig.h"

namespace gts::math
{
    struct TriangleProjection
    {
        glm::vec3 barycentric;
        glm::vec3 offset;
    };

    // The offset points from the closest point on the triangle to the query.
    TriangleProjection
    projectOntoTriangle(const glm::vec3& point, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c);
} // namespace gts::math
