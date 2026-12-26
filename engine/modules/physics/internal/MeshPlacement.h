#pragma once

#include <memory>
#include <optional>
#include <cstdint>

#include "GlmConfig.h"
#include "PhysicsRaycast.h"

namespace gts::physics
{
    struct CapsuleSweep;
    struct ColliderContact;
    struct ResolvedColliderShape;
    struct TriangleMeshData;

    struct MeshPlacement
    {
        std::shared_ptr<const TriangleMeshData> data;
        glm::dvec3                              origin;
        glm::dmat3                              axes;
        glm::dvec3                              scale;

        glm::dvec3                vertex(uint32_t index) const;
        std::optional<MeshRayHit> castRay(const glm::dvec3& start, const glm::dvec3& ray, double maxDistance) const;
        bool                      sweep(CapsuleSweep& query) const;
        bool                      overlaps(const ResolvedColliderShape& other, ColliderContact* contact) const;
    };
} // namespace gts::physics
