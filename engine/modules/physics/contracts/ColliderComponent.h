#pragma once

#include <vector>

#include "ColliderShape.h"
#include "Entity.h"

class ECSWorld;
struct TransformComponent;

struct ColliderComponent
{
    std::vector<gts::physics::ColliderShape> shapes;
};

namespace gts::physics
{
    void validateColliderHierarchy(const ECSWorld& world, Entity root, Entity parent, const TransformComponent& local);
} // namespace gts::physics
