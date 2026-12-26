#pragma once

#include <optional>

#include "ColliderShape.h"
#include "GlmConfig.h"

namespace gts::physics
{
    // Returns the first nonnegative ray parameter in the bounds. Keep the
    // direction unnormalized when transforming a world ray into local space.
    [[nodiscard]] std::optional<double> rayBoundsEntry(const glm::dvec3& origin,
                                                       const glm::dvec3& direction,
                                                       const glm::dvec3& minimum,
                                                       const glm::dvec3& maximum);

    struct MeshRayHit
    {
        glm::dvec3 point;
        glm::dvec3 normal;
        double     distance;
    };

    [[nodiscard]] std::optional<MeshRayHit> raycastTriangleMesh(const ColliderShape& mesh,
                                                                const glm::mat4&     world,
                                                                const glm::dvec3&    origin,
                                                                const glm::dvec3&    direction,
                                                                double               maxDistance);
} // namespace gts::physics
