#include "TriangleProjection.h"

namespace gts::math
{
    TriangleProjection
    projectOntoTriangle(const glm::vec3& point, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c)
    {
        // Retain the offset from the nearest point, including beyond a panel boundary.
        // Test the vertex and edge regions before computing a face projection.
        const auto  ab      = b - a;
        const auto  ac      = c - a;
        const auto  ap      = point - a;
        const float alongAB = glm::dot(ap, ab);
        const float alongAC = glm::dot(ap, ac);
        if (alongAB <= 0 && alongAC <= 0)
            return {{1, 0, 0}, ap};

        const auto  bp      = point - b;
        const auto  bc      = c - b;
        const float alongBA = -glm::dot(bp, ab);
        const float alongBC = glm::dot(bp, bc);
        if (alongBA <= 0 && alongBC <= 0)
            return {{0, 1, 0}, bp};

        const auto  normal = glm::cross(ab, ac);
        const float areaC  = glm::dot(glm::cross(ab, ap), normal);
        if (areaC <= 0 && alongAB > 0 && alongBA > 0)
        {
            const float t = alongAB / (alongAB + alongBA);
            return {{1 - t, t, 0}, ap - t * ab};
        }

        const auto  cp      = point - c;
        const float alongCA = -glm::dot(cp, ac);
        const float alongCB = -glm::dot(cp, bc);
        if (alongCA <= 0 && alongCB <= 0)
            return {{0, 0, 1}, cp};

        const float areaB = glm::dot(glm::cross(ap, ac), normal);
        if (areaB <= 0 && alongAC > 0 && alongCA > 0)
        {
            const float t = alongAC / (alongAC + alongCA);
            return {{1 - t, 0, t}, ap - t * ac};
        }
        const float areaSquared = glm::dot(normal, normal);
        if (areaB + areaC >= areaSquared && alongBC > 0 && alongCB > 0)
        {
            const float t = alongBC / (alongBC + alongCB);
            return {{0, 1 - t, t}, bp - t * bc};
        }

        const float u = areaB / areaSquared;
        const float v = areaC / areaSquared;
        return {{1 - (u + v), u, v}, ap - u * ab - v * ac};
    }
} // namespace gts::math
