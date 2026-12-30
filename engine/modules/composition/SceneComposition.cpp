#include "SceneComposition.h"

#include <stdexcept>
#include <unordered_map>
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
        assets::AssetManifest loadVisualManifest(const std::filesystem::path& assetsRoot, const std::string& path)
        {
            return assets::loadAssetManifestOrThrow((assetsRoot / path).string());
        }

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
            rendering::VisualAsset asset(context, definition, glm::vec4(visual.tint, 1), visual.unlit, visual.appearance);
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

        // One instantiation reads each definition once. Later loads pick up saved editor changes.
        struct SpawnDefinitions
        {
            std::unordered_map<std::string, assets::AssetManifest> visuals;
        };

        Entity instantiateNode(const Node&                  node,
                               const EcsControllerContext&  context,
                               Entity                       parent,
                               const std::filesystem::path& assetsRoot,
                               SpawnDefinitions&            definitions)
        {
            auto&       world  = context.world;
            const auto* visual = std::get_if<Visual>(&node.source);
            Entity      entity;
            if (visual)
            {
                if (definitions.visuals.empty())
                    modelInstances(world, context);
                const auto [entry, inserted] = definitions.visuals.try_emplace(visual->manifest);
                if (inserted)
                    entry->second = loadVisualManifest(assetsRoot, visual->manifest);
                entity = instantiateVisual(*visual, entry->second, context, node.local, node.colliders, parent);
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
                    effect->apply(world, entity, assetsRoot);
                }
                transform::attachOwnedChild(world, entity, parent, node.name);
                if (const auto* prefab = std::get_if<PrefabReference>(&node.source))
                {
                    kind = Kind::Prefab;
                    if (!validCompositionName(prefab->name) || !node.children.empty())
                        throw std::runtime_error("Invalid prefab placement: " + node.name);
                    if (!prefab->definition)
                        throw std::runtime_error("Unresolved prefab: " + prefab->name);
                    // The instance's local transform replaces the definition's authoring placement.
                    for (const auto& child : prefab->definition->children)
                        instantiateNode(child, context, entity, assetsRoot, definitions);
                }
                else
                    for (const auto& child : node.children)
                        instantiateNode(child, context, entity, assetsRoot, definitions);
                world.addComponent(entity, CompositionNodeComponent{kind});
            }
            catch (...)
            {
                world.destroyEntity(entity);
                throw;
            }
            return entity;
        }

    } // namespace

    void
    Node::setColliders(ECSWorld& world, Entity entity, const std::filesystem::path& assetsRoot, ColliderOverride shapes)
    {
        std::vector<physics::ColliderShape> active;
        if (const auto* visual = std::get_if<Visual>(&source))
        {
            auto definition = loadVisualManifest(assetsRoot, visual->manifest);
            active          = resolveColliders(world, definition, shapes);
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
                                           const std::filesystem::path&         assetsRoot,
                                           std::vector<physics::ColliderShape>* defaults) const
    {
        auto                   definition = loadVisualManifest(assetsRoot, manifest);
        rendering::VisualAsset asset(context, definition, glm::vec4(tint, 1), unlit, appearance);
        if (defaults)
            *defaults = resolveColliders(context.world, definition, std::nullopt);
        return asset;
    }

    Entity Visual::instantiate(const EcsControllerContext&  context,
                               const TransformComponent&    local,
                               const std::filesystem::path& assetsRoot,
                               const ColliderOverride&      colliders,
                               Entity                       parent) const
    {
        modelInstances(context.world, context);
        return instantiateVisual(*this, loadVisualManifest(assetsRoot, manifest), context, local, colliders, parent);
    }

    void Effect::apply(ECSWorld& world, Entity entity, const std::filesystem::path& assetsRoot) const
    {
        validatePath();
        ParticleEffectComponent component;
        component.effectPath       = (assetsRoot / ".." / "particles" / path).lexically_normal().generic_string();
        component.enabled          = enabled;
        component.intensityScale   = intensityScale;
        component.emissionStrength = emissionStrength;
        component.preload(world);
        world.addComponent(entity, component);
    }

    Entity
    Node::instantiate(const EcsControllerContext& context, Entity parent, const std::filesystem::path& assetsRoot) const
    {
        SpawnDefinitions definitions;
        return instantiateNode(*this, context, parent, assetsRoot, definitions);
    }

    Entity Composition::instantiate(const EcsControllerContext& context, const std::filesystem::path& assetsRoot) const
    {
        auto&        world = context.world;
        const Entity root  = world.createEntityWith(placement);
        try
        {
            SpawnDefinitions definitions;
            for (const auto& child : children)
                instantiateNode(child, context, root, assetsRoot, definitions);
        }
        catch (...)
        {
            world.destroyEntity(root);
            throw;
        }
        return root;
    }
} // namespace gts::scene
