#pragma once
#include <limits>
#include <string>
#include "Entity.h"
class ECSWorld;

namespace gts::tools
{
    inline constexpr EntityId InvalidToolEntityId = std::numeric_limits<EntityId>::max();

    // Viewport picks inside a linked definition select its placement.
    struct ToolPrefabInstanceComponent
    {
    };

    Entity invalidToolEntity();

    bool isValidToolEntity(Entity entity);

    std::string entityDisplayName(const ECSWorld& world, Entity entity);

    bool entitySelectable(const ECSWorld& world, Entity entity);

    bool showSelectionBounds(const ECSWorld& world, Entity entity);

    bool isToolInternalEntity(const ECSWorld& world, Entity entity);
} // namespace gts::tools
