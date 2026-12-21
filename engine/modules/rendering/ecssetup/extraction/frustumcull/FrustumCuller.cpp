#include "FrustumCuller.h"

FrustumPlanes FrustumCuller::extractPlanesFromMatrix(const glm::mat4& viewProjection)
{
    const glm::mat4& m = viewProjection;
    FrustumPlanes    extracted{};

    // Each plane is stored as (normal.x, normal.y, normal.z, distance).
    // Row indices follow GLM column-major convention: m[col][row].

    // Left   : col3 + col0
    extracted[0] = glm::vec4(m[0][3] + m[0][0], m[1][3] + m[1][0], m[2][3] + m[2][0], m[3][3] + m[3][0]);

    // Right  : col3 - col0
    extracted[1] = glm::vec4(m[0][3] - m[0][0], m[1][3] - m[1][0], m[2][3] - m[2][0], m[3][3] - m[3][0]);

    // Bottom : col3 + col1
    extracted[2] = glm::vec4(m[0][3] + m[0][1], m[1][3] + m[1][1], m[2][3] + m[2][1], m[3][3] + m[3][1]);

    // Top    : col3 - col1
    extracted[3] = glm::vec4(m[0][3] - m[0][1], m[1][3] - m[1][1], m[2][3] - m[2][1], m[3][3] - m[3][1]);

    // Near   : col3 + col2
    extracted[4] = glm::vec4(m[0][3] + m[0][2], m[1][3] + m[1][2], m[2][3] + m[2][2], m[3][3] + m[3][2]);

    // Far    : col3 - col2
    extracted[5] = glm::vec4(m[0][3] - m[0][2], m[1][3] - m[1][2], m[2][3] - m[2][2], m[3][3] - m[3][2]);

    return extracted;
}

bool FrustumCuller::isSphereVisible(const FrustumPlanes& frustum, const glm::vec3& center, const float radius)
{
    const float radiusSquared = radius * radius;
    for (const glm::vec4& plane : frustum)
    {
        const glm::vec3 normal(plane);
        const float     distance = glm::dot(normal, center) + plane.w;
        // Scale the radius for unnormalised planes and keep spheres touching the boundary.
        if (distance < 0.0f && distance * distance > radiusSquared * glm::dot(normal, normal))
            return false;
    }
    return true;
}

bool FrustumCuller::isVisible(const FrustumPlanes& frustum, const glm::vec3& worldMin, const glm::vec3& worldMax)
{
    for (const glm::vec4& plane : frustum)
    {
        // Positive vertex: pick the corner maximally aligned with the plane normal.
        glm::vec3 positive{plane.x >= 0.0f ? worldMax.x : worldMin.x,
                           plane.y >= 0.0f ? worldMax.y : worldMin.y,
                           plane.z >= 0.0f ? worldMax.z : worldMin.z};

        // If the positive vertex is outside this plane, the AABB is culled.
        if (plane.x * positive.x + plane.y * positive.y + plane.z * positive.z + plane.w < 0.0f)
        {
            return false;
        }
    }
    return true;
}
