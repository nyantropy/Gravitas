#pragma once

#include <optional>
#include <vector>

#include "SweepHit.h"
#include "Entity.h"
#include "GlmConfig.h"

namespace gts::physics
{
    struct ColliderShape;
}

struct CollisionEvent;

class IGtsPhysicsModule
{
    public:
    virtual ~IGtsPhysicsModule();

    virtual const std::vector<CollisionEvent>& getCollisions() const = 0;

    [[nodiscard]] virtual std::optional<gts::physics::SweepHit> sweep(const gts::physics::ColliderShape& shape,
                                                                      const glm::mat4&                   world,
                                                                      const glm::dvec3&                  displacement,
                                                                      Entity ignore = INVALID_ENTITY) const = 0;
};
