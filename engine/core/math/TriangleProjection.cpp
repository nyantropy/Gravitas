#include "TriangleProjection.h"

#include <algorithm>

namespace gts::math
{
    TriangleProjection
    projectOntoTriangle(const glm::vec3& point, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c)
    {
        const auto  ab          = b - a;
        const auto  ac          = c - a;
        const auto  ap          = point - a;
        const auto  normal      = glm::cross(ab, ac);
        const float areaSquared = glm::dot(normal, normal);
        if (areaSquared > 0)
        {
            const float u = glm::dot(glm::cross(ap, ac), normal) / areaSquared;
            const float v = glm::dot(glm::cross(ab, ap), normal) / areaSquared;
            if (u >= 0 && v >= 0 && u + v <= 1)
                return {{1 - (u + v), u, v}, ap - u * ab - v * ac};
        }

        // Retain the offset from the nearest point, including beyond a panel boundary.
        TriangleProjection closest{{1, 0, 0}, ap};
        const glm::vec3    vertices[] = {a, b, c};
        for (int j = 0; j < 3; ++j)
        {
            const int   k             = (j + 1) % 3;
            const auto  edge          = vertices[k] - vertices[j];
            const float lengthSquared = glm::dot(edge, edge);
            if (lengthSquared == 0)
                continue;
            const auto  delta  = point - vertices[j];
            const float u      = std::clamp(glm::dot(delta, edge) / lengthSquared, 0.0f, 1.0f);
            const auto  offset = delta - u * edge;
            if (glm::dot(offset, offset) < glm::dot(closest.offset, closest.offset))
            {
                closest.offset         = offset;
                closest.barycentric    = glm::vec3(0);
                closest.barycentric[j] = 1 - u;
                closest.barycentric[k] = u;
            }
        }
        return closest;
    }
} // namespace gts::math
