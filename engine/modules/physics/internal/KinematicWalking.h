#pragma once

#include <optional>

#include "Entity.h"
#include "GlmConfig.h"

class PhysicsWorld;

namespace gts::physics
{
    struct ResolvedColliderShape;

    std::optional<glm::vec3> walkCapsule(const PhysicsWorld&          physics,
                                         Entity                       entity,
                                         const ResolvedColliderShape& capsule,
                                         const glm::vec3&             origin,
                                         const glm::dvec3&            displacement);
} // namespace gts::physics
