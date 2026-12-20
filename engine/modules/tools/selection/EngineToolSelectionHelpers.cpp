#include "EngineToolSelectionHelpers.h"
#include "DebugDrawRenderableComponent.h"
#include "ECSWorld.h"
#include "ToolEntityLabelComponent.h"

namespace gts::tools
{
    Entity invalidToolEntity()
    {
        return Entity{InvalidToolEntityId};
    }

    bool isValidToolEntity(Entity entity)
    {
        return entity.id != InvalidToolEntityId;
    }

    std::string entityDisplayName(const ECSWorld& world, Entity entity)
    {
        if (!isValidToolEntity(entity))
            return "NO ENTITY";

        if (world.hasComponent<ToolEntityLabelComponent>(entity))
        {
            const auto& label = world.getComponent<ToolEntityLabelComponent>(entity);
            if (!label.name.empty())
                return label.name;
        }

        return "Entity " + std::to_string(entity.id);
    }

    bool entitySelectable(const ECSWorld& world, Entity entity)
    {
        if (!isValidToolEntity(entity))
            return false;

        if (!world.hasComponent<ToolEntityLabelComponent>(entity))
            return true;

        return world.getComponent<ToolEntityLabelComponent>(entity).selectable;
    }

    bool isToolInternalEntity(const ECSWorld& world, Entity entity)
    {
        if (!isValidToolEntity(entity))
            return false;

        if (world.hasComponent<gts::debugdraw::DebugDrawRenderableComponent>(entity))
            return true;

        return world.hasComponent<ToolEntityLabelComponent>(entity) &&
               world.getComponent<ToolEntityLabelComponent>(entity).category == "Tools";
    }
} // namespace gts::tools
