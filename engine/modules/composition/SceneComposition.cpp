#include "SceneComposition.h"

#include <stdexcept>
#include <utility>
#include <variant>

#include "AssetColliders.h"
#include "AssetManifest.h"
#include "ColliderComponent.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "GtsModels.h"
#include "ParticleEffectComponent.h"
#include "HierarchyComponent.h"
#include "TransformHierarchyHelpers.h"
#include "VisualAsset.h"

namespace gts::scene
{
    namespace
    {
        std::vector<physics::ColliderShape>
        resolveColliders(ECSWorld& world, const assets::AssetManifest& definition, const ColliderOverride& shapes)
        {
            return assets::resolveAssetColliders(world, definition, shapes ? *shapes : definition.colliders);
        }

        Entity instantiateVisual(const Visual&                visual,
                                 const assets::AssetManifest& definition,
                                 const EcsControllerContext&  context,
                                 const TransformComponent&    local,
                                 const ColliderOverride&      colliders,
                                 Entity                       parent)
        {
            const auto             active = resolveColliders(context.world, definition, colliders);
            rendering::VisualAsset asset(
                context, definition, glm::vec4(visual.tint, 1), visual.unlit, visual.appearance);
            asset.preload(context);
            const Entity entity = asset.instantiate(context.world, local);
            try
            {
                physics::setStaticColliders(context.world, entity, parent, active);
            }
            catch (...)
            {
                context.world.destroyEntity(entity);
                throw;
            }
            return entity;
        }

        Entity instantiateNode(const Node&                 node,
                               const EcsControllerContext& context,
                               Entity                      parent,
                               const assets::AssetCatalog& catalog)
        {
            auto&       world  = context.world;
            const auto* visual = std::get_if<Visual>(&node.source);
            Entity      entity;
            if (visual)
            {
                modelInstances(world, context);
                entity = instantiateVisual(
                    *visual, catalog.model(visual->modelId), context, node.local, node.colliders, parent);
            }
            else
                entity = world.createEntityWith(node.local);
            try
            {
                if (!visual && node.colliders)
                {
                    node.validateColliders(*node.colliders);
                    physics::setStaticColliders(world, entity, parent, *node.colliders);
                }
                using Kind = CompositionNodeComponent::Kind;
                auto kind  = visual ? Kind::Visual : Kind::Group;
                if (const auto* terrain = std::get_if<Terrain>(&node.source))
                {
                    kind = Kind::Terrain;
                    terrain->apply(world, entity, parent);
                }
                else if (const auto* light = std::get_if<PointLightComponent>(&node.source))
                {
                    kind = Kind::Light;
                    world.addComponent(entity, *light);
                }
                else if (const auto* effect = std::get_if<Effect>(&node.source))
                {
                    kind = Kind::Effect;
                    effect->apply(world, entity, catalog);
                }
                if (parent != INVALID_ENTITY)
                    transform::attachOwnedChild(world, entity, parent, node.name);
                if (const auto* water = std::get_if<Water>(&node.source))
                {
                    kind = std::holds_alternative<PaintedWater>(water->shape)  ? Kind::WaterSurface
                           : std::holds_alternative<Watercourse>(water->shape) ? Kind::Watercourse
                                                                               : Kind::Waterfall;
                    water->apply(world, entity, catalog);
                }
                if (const auto* prefab = std::get_if<PrefabReference>(&node.source))
                {
                    kind = Kind::Prefab;
                    if (!validCompositionName(prefab->id) || !node.children.empty())
                        throw std::runtime_error("Invalid prefab placement: " + node.name);
                    if (!prefab->definition || prefab->definition->id != prefab->id)
                        throw std::runtime_error("Unresolved prefab: " + prefab->id);
                    // The instance's local transform replaces the definition's authoring placement.
                    for (const auto& child : prefab->definition->children)
                        instantiateNode(child, context, entity, catalog);
                }
                else
                    for (const auto& child : node.children)
                        instantiateNode(child, context, entity, catalog);
                const auto* link = std::get_if<PrefabReference>(&node.source);
                world.addComponent(entity,
                                   CompositionNodeComponent{kind,
                                                            link ? link->id : std::string{},
                                                            node.marker ? node.marker->id : std::string{}});
            }
            catch (...)
            {
                world.destroyEntity(entity);
                throw;
            }
            return entity;
        }

    } // namespace

    Entity findMarker(const ECSWorld& world, Entity placement, std::string_view id)
    {
        if (id.empty() || !world.hasComponent<HierarchyComponent>(placement))
            return INVALID_ENTITY;
        for (const auto child : world.getComponent<HierarchyComponent>(placement).children)
        {
            if (!world.hasComponent<CompositionNodeComponent>(child))
                continue;
            const auto& node = world.getComponent<CompositionNodeComponent>(child);
            if (node.markerId == id)
                return child;
            if (node.kind == CompositionNodeComponent::Kind::Prefab)
                continue;
            const auto found = findMarker(world, child, id);
            if (found != INVALID_ENTITY)
                return found;
        }
        return INVALID_ENTITY;
    }

    void Node::preload(const EcsControllerContext& context, const assets::AssetCatalog& catalog) const
    {
        if (const auto* visual = std::get_if<Visual>(&source))
            visual->prepare(context, catalog).preload(context);
        if (const auto* water = std::get_if<Water>(&source))
        {
            water->validate(catalog);
            const auto* fall = std::get_if<Waterfall>(&water->shape);
            if (fall && !fall->sprayId.empty())
            {
                ParticleEffectComponent spray{
                    catalog.resolve({assets::AssetKind::Particle, fall->sprayId}).path.generic_string()};
                spray.preload(context.world);
            }
        }
        if (const auto* effect = std::get_if<Effect>(&source))
        {
            ParticleEffectComponent particle{
                catalog.resolve({assets::AssetKind::Particle, effect->id}).path.generic_string()};
            particle.preload(context.world);
        }
        const auto* link = std::get_if<PrefabReference>(&source);
        if (link && (!link->definition || link->definition->id != link->id))
            throw std::invalid_argument("Unresolved prefab: " + link->id);
        for (const auto& child : link ? link->definition->children : children)
            child.preload(context, catalog);
    }

    void
    Node::setColliders(ECSWorld& world, Entity entity, const assets::AssetCatalog& catalog, ColliderOverride shapes)
    {
        std::vector<physics::ColliderShape> active;
        if (const auto* visual = std::get_if<Visual>(&source))
        {
            const auto& definition = catalog.model(visual->modelId);
            active                 = resolveColliders(world, definition, shapes);
        }
        else
        {
            if (shapes)
                active = *shapes;
            validateColliders(active);
        }
        const Entity parent = world.getComponent<HierarchyComponent>(entity).parent;
        physics::setStaticColliders(world, entity, parent, active);
        colliders = std::move(shapes);
    }

    rendering::VisualAsset Visual::prepare(const EcsControllerContext&          context,
                                           const assets::AssetCatalog&          catalog,
                                           std::vector<physics::ColliderShape>* defaults) const
    {
        const auto&            definition = catalog.model(modelId);
        rendering::VisualAsset asset(context, definition, glm::vec4(tint, 1), unlit, appearance);
        if (defaults)
            *defaults = resolveColliders(context.world, definition, std::nullopt);
        return asset;
    }

    Entity Visual::instantiate(const EcsControllerContext& context,
                               const TransformComponent&   local,
                               const assets::AssetCatalog& catalog,
                               const ColliderOverride&     colliders,
                               Entity                      parent) const
    {
        modelInstances(context.world, context);
        return instantiateVisual(*this, catalog.model(modelId), context, local, colliders, parent);
    }

    void Effect::apply(ECSWorld& world, Entity entity, const assets::AssetCatalog& catalog) const
    {
        ParticleEffectComponent component;
        component.effectPath       = catalog.resolve({assets::AssetKind::Particle, id}).path.generic_string();
        component.enabled          = enabled;
        component.intensityScale   = intensityScale;
        component.emissionStrength = emissionStrength;
        component.preload(world);
        world.addComponent(entity, component);
    }

    Entity
    Node::instantiate(const EcsControllerContext& context, Entity parent, const assets::AssetCatalog& catalog) const
    {
        return instantiateNode(*this, context, parent, catalog);
    }

    Entity Composition::instantiate(const EcsControllerContext& context, const assets::AssetCatalog& catalog) const
    {
        auto&        world = context.world;
        const Entity root  = world.createEntityWith(placement);
        try
        {
            for (const auto& child : children)
                instantiateNode(child, context, root, catalog);
        }
        catch (...)
        {
            world.destroyEntity(root);
            throw;
        }
        return root;
    }
} // namespace gts::scene
