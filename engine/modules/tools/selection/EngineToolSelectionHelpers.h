#pragma once
#include <limits>
#include <string>
#include "Entity.h"
class ECSWorld;

namespace gts::tools
{
    inline constexpr EntityId InvalidToolEntityId = std::numeric_limits<EntityId>::max();

    // Viewport picks inside a linked definition select its placement.
    bool        isLinkedPrefab(const ECSWorld& world, Entity entity);
    bool        isGeneratedObject(const ECSWorld& world, Entity entity);
    std::string entityCategory(const ECSWorld& world, Entity entity);

    Entity selectionProxyTarget(const ECSWorld& world, Entity entity);
    Entity parentOf(const ECSWorld& world, Entity entity);
    Entity linkedPrefabParent(const ECSWorld& world, Entity entity);
    Entity invalidToolEntity();

    bool isValidToolEntity(Entity entity);

    std::string entityDisplayName(const ECSWorld& world, Entity entity);

    bool entitySelectable(const ECSWorld& world, Entity entity);

    bool isToolInternalEntity(const ECSWorld& world, Entity entity);
} // namespace gts::tools
