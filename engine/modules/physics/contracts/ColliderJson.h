#pragma once

#include <span>
#include <vector>

#include "ColliderShape.h"
#include "GtsJsonValue.h"

namespace gts::physics
{
    std::vector<ColliderShape> readColliders(const GtsJsonValue& owner, const glm::mat4& placement);
    GtsJsonValue               writeColliders(std::span<const ColliderShape> shapes);
} // namespace gts::physics
