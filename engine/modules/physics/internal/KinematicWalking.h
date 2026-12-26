#pragma once

#include <optional>

#include "Entity.h"
#include "GlmConfig.h"

class PhysicsWorld;
struct KinematicWalkerComponent;

namespace gts::physics
{
    struct ResolvedColliderShape;

    std::optional<glm::vec3> walkCapsule(const PhysicsWorld&          physics,
                                         Entity                       entity,
                                         const ResolvedColliderShape& capsule,
                                         const glm::vec3&             origin,
                                         KinematicWalkerComponent&    motion,
                                         float                        dt);
} // namespace gts::physics
