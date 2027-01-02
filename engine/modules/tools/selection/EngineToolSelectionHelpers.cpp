#include "EngineToolSelectionHelpers.h"
#include "DebugDrawRenderableComponent.h"
#include "ECSWorld.h"
#include "HierarchyComponent.h"
#include "SceneComposition.h"
#include "ToolEntityLabelComponent.h"
#include "ToolPrefabAnchorComponent.h"
#include "TransformHierarchyHelpers.h"

namespace gts::tools
{
    Entity parentOf(const ECSWorld& world, Entity entity)
    {
        return world.hasComponent<HierarchyComponent>(entity) ? world.getComponent<HierarchyComponent>(entity).parent
                                                              : INVALID_ENTITY;
    }

    Entity selectionProxyTarget(const ECSWorld& world, Entity entity)
    {
        if (!world.hasComponent<ToolSelectionProxyComponent>(entity))
            return INVALID_ENTITY;
        const auto& proxy = world.getComponent<ToolSelectionProxyComponent>(entity);
        if (!proxy.enabled || !world.hasComponent<ToolPrefabAnchorComponent>(proxy.anchor))
            return INVALID_ENTITY;
        const auto& prefab = world.getComponent<ToolPrefabAnchorComponent>(proxy.anchor);
        const auto  root   = transform::findAttachment(world, proxy.anchor, prefab.name);
        return scene::findMarker(world, root, proxy.markerId);
    }

    bool isLinkedPrefab(const ECSWorld& world, Entity entity)
    {
        return world.hasComponent<scene::CompositionNodeComponent>(entity) &&
               world.getComponent<scene::CompositionNodeComponent>(entity).kind ==
                   scene::CompositionNodeComponent::Kind::Prefab;
    }

    bool isGeneratedObject(const ECSWorld& world, Entity entity)
    {
        for (auto current = entity; current != INVALID_ENTITY; current = parentOf(world, current))
            if (world.hasComponent<ToolGeneratedComponent>(current))
                return true;
        return false;
    }

    std::string entityCategory(const ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<scene::CompositionNodeComponent>(entity))
        {
            using Kind = scene::CompositionNodeComponent::Kind;
            switch (world.getComponent<scene::CompositionNodeComponent>(entity).kind)
            {
            case Kind::Group:
                return "Group";
            case Kind::Visual:
                return "Object";
            case Kind::Light:
                return "Light";
            case Kind::Effect:
                return "Effect";
            case Kind::Prefab:
                return "Prefab";
            case Kind::WaterSurface:
                return "Water Surface";
            case Kind::Watercourse:
                return "Watercourse";
            case Kind::Waterfall:
                return "Waterfall";
            case Kind::Terrain:
                return "Terrain";
            }
        }
        if (world.hasComponent<ToolEntityLabelComponent>(entity))
            return world.getComponent<ToolEntityLabelComponent>(entity).category;
        return {};
    }

    Entity linkedPrefabParent(const ECSWorld& world, Entity entity)
    {
        for (auto parent = parentOf(world, entity); parent != INVALID_ENTITY; parent = parentOf(world, parent))
            if (isLinkedPrefab(world, parent))
                return parent;
        return INVALID_ENTITY;
    }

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

        if (world.hasComponent<HierarchyComponent>(entity))
        {
            const auto& name = world.getComponent<HierarchyComponent>(entity).ownedAttachmentName;
            if (!name.empty())
                return name;
        }
        return "Entity";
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
