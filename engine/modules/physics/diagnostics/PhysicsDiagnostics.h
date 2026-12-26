#pragma once

#include <cstddef>
#include <vector>

#include "ColliderShape.h"
#include "GlmConfig.h"

class IGtsPhysicsModule;

namespace gts::physics
{
    struct ColliderLine
    {
        glm::vec3 start;
        glm::vec3 end;
    };

    void appendColliderOutline(const ColliderShape& shape, const glm::mat4& world, std::vector<ColliderLine>& lines);

    void recordPhysicsDebugProfile(IGtsPhysicsModule& physics,
                                   std::size_t        colliderCount,
                                   std::size_t        segmentCount,
                                   double             debugRenderMs);
} // namespace gts::physics
