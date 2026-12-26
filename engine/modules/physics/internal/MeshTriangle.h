#pragma once

#include <array>

#include "GlmConfig.h"

namespace gts::physics
{
    struct ColliderContact;
    struct MeshPlacement;
    struct ResolvedColliderShape;

    struct MeshTriangle
    {
        MeshTriangle(const MeshPlacement& mesh, const glm::uvec3& indices);
        bool projectsInside(const glm::dvec3& point) const;
        bool overlaps(const ResolvedColliderShape& other, ColliderContact* contact) const;

        std::array<glm::dvec3, 3> vertices;
        glm::dvec3                normal;
    };
} // namespace gts::physics
