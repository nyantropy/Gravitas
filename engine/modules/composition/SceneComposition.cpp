#include "SceneComposition.h"

#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>

#include "AssetColliders.h"
#include "AssetManifest.h"
#include "ColliderComponent.h"
#include "ColliderJson.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "GtsJsonParser.h"
#include "GtsModels.h"
#include "ParticleEffectComponent.h"
#include "HierarchyComponent.h"
#include "TransformHierarchyHelpers.h"
#include "VisualAsset.h"

namespace gts::scene
{
    namespace
    {
        constexpr int CompositionVersion = 4;

        TransformComponent readTransform(const GtsJsonValue& value)
        {
            TransformComponent transform;
            transform.position = value.requireVec3("position");
            transform.rotation = value.requireVec3("rotation");
            transform.scale    = value.requireVec3("scale");
            if (glm::any(glm::equal(transform.scale, glm::vec3(0))))
                throw std::runtime_error("Composition scale cannot be zero");
            return transform;
        }

        GtsJsonValue writeTransform(const TransformComponent& transform)
        {
            return GtsJsonValue::Object{
                {"position", transform.position}, {"rotation", transform.rotation}, {"scale", transform.scale}};
        }

        enum class Resource
        {
            Manifest,
            Effect
        };

        void validatePath(const std::string& relative, Resource resource)
        {
            const bool                  particle = resource == Resource::Effect;
            const std::filesystem::path path(relative);
            if (relative.find_first_of(":\\") != std::string::npos || relative.find('\0') != std::string::npos ||
                path.has_root_path() || (particle ? path.extension() != ".json" : path.filename() != "asset.json") ||
                path.lexically_normal() != path || *path.begin() == "..")
                throw std::runtime_error(particle ? "Expected a JSON path relative to the particles directory"
                                                  : "Expected an asset.json path relative to the assets directory");
        }

        void validateColliderSource(const NodeSource& source, const std::vector<physics::ColliderShape>& shapes)
        {
            if (std::holds_alternative<Terrain>(source))
                throw std::invalid_argument("Terrain provides its own collision surface");
            if (std::holds_alternative<Visual>(source))
                return;
            for (const auto& shape : shapes)
                if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                    throw std::invalid_argument("Mesh colliders require a visual asset");
        }

        std::vector<Node> readChildren(const GtsJsonValue& parent, const glm::mat4& parentWorld)
        {
            std::vector<Node>               nodes;
            std::unordered_set<std::string> names;
            for (const auto& entry : parent.requireArray("children"))
            {
                auto& node = nodes.emplace_back();
                node.name  = entry.requireNonBlankString("name");
                if (!names.insert(node.name).second)
                    throw std::runtime_error("Duplicate sibling name: " + node.name);

                node.local       = readTransform(entry.requireObject("local"));
                const auto& type = entry.requireString("type");
                if (type == "visual")
                {
                    auto& visual    = node.source.emplace<Visual>();
                    visual.manifest = entry.requireNonBlankString("manifest");
                    validatePath(visual.manifest, Resource::Manifest);
                    if (entry.find("appearance"))
                        visual.appearance = entry.requireNonBlankString("appearance");
                    visual.unlit = entry.find("unlitTint") != nullptr;
                    if (visual.unlit && entry.find("tint"))
                        throw std::runtime_error("Specify either tint or unlitTint for a visual");
                    if (visual.unlit || entry.find("tint"))
                    {
                        visual.tint = entry.requireVec3(visual.unlit ? "unlitTint" : "tint");
                        if (glm::any(glm::lessThan(visual.tint, glm::vec3(0))) ||
                            glm::any(glm::greaterThan(visual.tint, glm::vec3(1))))
                            throw std::runtime_error("Visual tint must be between zero and one");
                    }
                }
                else if (type == "terrain")
                {
                    auto& patch         = node.source.emplace<Terrain>();
                    patch.size          = {entry.requireFloat("width"), entry.requireFloat("depth")};
                    patch.cells         = {entry.requireInt32("cellsX"), entry.requireInt32("cellsZ")};
                    const auto& samples = entry.requireArray("heights");
                    patch.heights.clear();
                    for (const auto& value : samples)
                    {
                        const auto height = value.tryFloat();
                        if (!height)
                            throw std::invalid_argument("Invalid terrain height in " + node.name);
                        patch.heights.push_back(*height);
                    }
                    if (entry.find("tint"))
                        patch.tint = entry.requireVec3("tint");
                    if (entry.find("colors"))
                        for (const auto& sample : entry.requireArray("colors", 1))
                        {
                            const auto* rgb = sample.tryArray();
                            if (!rgb || rgb->size() != 3)
                                throw std::invalid_argument("Expected RGB samples in " + node.name);
                            auto& color = patch.colors.emplace_back();
                            for (int i = 0; i < 3; ++i)
                            {
                                const auto value = (*rgb)[i].tryFloat();
                                if (!value)
                                    throw std::invalid_argument("Expected RGB numbers in " + node.name);
                                color[i] = *value;
                            }
                        }
                    patch.validate();
                }
                else if (type == "pointLight")
                {
                    auto& light = node.source.emplace<PointLightComponent>();
                    light.color = entry.requireVec3("color");
                    if (glm::any(glm::lessThan(light.color, glm::vec3(0))))
                        throw std::runtime_error("Negative light color");
                    light.intensity    = entry.floatOr("intensity", light.intensity, {0});
                    light.range        = entry.floatOr("range", light.range, {0});
                    light.falloff      = entry.floatOr("falloff", light.falloff, {0, 1});
                    light.priority     = entry.int32Or("priority", light.priority);
                    light.castsShadows = entry.boolOr("castsShadows", light.castsShadows);
                    light.enabled      = entry.boolOr("enabled", light.enabled);
                }
                else if (type == "effect")
                {
                    auto& effect = node.source.emplace<Effect>();
                    effect.path  = entry.requireNonBlankString("path");
                    validatePath(effect.path, Resource::Effect);
                    effect.intensityScale   = entry.floatOr("intensityScale", effect.intensityScale, {0});
                    effect.emissionStrength = entry.floatOr("emissionStrength", effect.emissionStrength, {0});
                    effect.enabled          = entry.boolOr("enabled", effect.enabled);
                }
                else if (type == "prefab")
                {
                    const auto& name = entry.requireNonBlankString("prefab");
                    if (!validCompositionName(name) || entry.find("children"))
                        throw std::runtime_error("Invalid prefab placement: " + node.name);
                    node.source = PrefabReference{name, nullptr};
                }
                else if (type != "group")
                    throw std::runtime_error("Unknown composition node type: " + type);

                const auto world = parentWorld * node.local.getModelMatrix();
                if (entry.find("colliders"))
                {
                    try
                    {
                        node.colliders = physics::readColliders(entry, world);
                        validateColliderSource(node.source, *node.colliders);
                    }
                    catch (const std::invalid_argument& error)
                    {
                        throw std::invalid_argument(node.name + ": " + error.what());
                    }
                }
                if (entry.find("children"))
                    node.children = readChildren(entry, world);
            }
            return nodes;
        }

        Composition readComposition(const GtsJsonValue& json)
        {
            const auto version = json.requireInt32("version");
            if (version != CompositionVersion)
                throw std::runtime_error("Unsupported composition version " + std::to_string(version) + ", expected " +
                                         std::to_string(CompositionVersion));
            const auto placement = readTransform(json.requireObject("placement"));
            return {json.requireNonBlankString("name"), placement, readChildren(json, placement.getModelMatrix())};
        }

        GtsJsonValue::Array writeChildren(const std::vector<Node>& nodes)
        {
            GtsJsonValue::Array entries;
            entries.reserve(nodes.size());
            for (const auto& node : nodes)
            {
                GtsJsonValue::Object entry{{"name", node.name}, {"local", writeTransform(node.local)}};
                if (const auto* visual = std::get_if<Visual>(&node.source))
                {
                    entry.emplace_back("type", "visual");
                    entry.emplace_back("manifest", visual->manifest);
                    if (!visual->appearance.empty())
                        entry.emplace_back("appearance", visual->appearance);
                    if (visual->unlit || visual->tint != glm::vec3(1))
                        entry.emplace_back(visual->unlit ? "unlitTint" : "tint", visual->tint);
                }
                else if (const auto* patch = std::get_if<Terrain>(&node.source))
                {
                    patch->validate();
                    entry.emplace_back("type", "terrain");
                    if (patch->tint != glm::vec3(1))
                        entry.emplace_back("tint", patch->tint);
                    if (!patch->colors.empty())
                        entry.emplace_back("colors", GtsJsonValue::Array(patch->colors.begin(), patch->colors.end()));
                    entry.emplace_back("width", patch->size.x);
                    entry.emplace_back("depth", patch->size.y);
                    entry.emplace_back("cellsX", patch->cells.x);
                    entry.emplace_back("cellsZ", patch->cells.y);
                    entry.emplace_back("heights", GtsJsonValue::Array(patch->heights.begin(), patch->heights.end()));
                }
                else if (const auto* light = std::get_if<PointLightComponent>(&node.source))
                {
                    entry.emplace_back("type", "pointLight");
                    entry.emplace_back("color", light->color);
                    entry.emplace_back("intensity", light->intensity);
                    entry.emplace_back("range", light->range);
                    entry.emplace_back("falloff", light->falloff);
                    entry.emplace_back("priority", light->priority);
                    entry.emplace_back("castsShadows", light->castsShadows);
                    entry.emplace_back("enabled", light->enabled);
                }
                else if (const auto* effect = std::get_if<Effect>(&node.source))
                {
                    entry.emplace_back("type", "effect");
                    entry.emplace_back("path", effect->path);
                    entry.emplace_back("intensityScale", effect->intensityScale);
                    entry.emplace_back("emissionStrength", effect->emissionStrength);
                    entry.emplace_back("enabled", effect->enabled);
                }
                else if (const auto* prefab = std::get_if<PrefabReference>(&node.source))
                {
                    entry.emplace_back("type", "prefab");
                    entry.emplace_back("prefab", prefab->name);
                }
                else
                    entry.emplace_back("type", "group");
                if (node.colliders)
                    entry.emplace_back("colliders", physics::writeColliders(*node.colliders));
                if (!node.children.empty())
                    entry.emplace_back("children", writeChildren(node.children));
                entries.emplace_back(std::move(entry));
            }
            return entries;
        }

        assets::AssetManifest loadVisualManifest(const std::filesystem::path& assetsRoot, const std::string& path)
        {
            validatePath(path, Resource::Manifest);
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
                    validateColliderSource(node.source, *node.colliders);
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

    bool validCompositionName(std::string_view name)
    {
        constexpr auto allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
        return !name.empty() && name.find_first_not_of(allowed) == std::string_view::npos;
    }

    std::shared_ptr<const Composition> CompositionLibrary::load(const std::filesystem::path& path)
    {
        const auto source            = std::filesystem::absolute(path).lexically_normal();
        const auto [entry, inserted] = documents.try_emplace(source);
        if (!inserted)
        {
            if (!entry->second)
                throw std::runtime_error("Circular prefab reference: " + source.string());
            return entry->second;
        }

        try
        {
            auto       document  = std::make_shared<Composition>(readComposition(GtsJsonParser::loadFile(source)));
            const auto directory = source.parent_path().parent_path() / "prefabs";
            const auto resolve   = [&](const auto& self, std::vector<Node>& nodes) -> void
            {
                for (auto& node : nodes)
                {
                    if (auto* prefab = std::get_if<PrefabReference>(&node.source))
                        prefab->definition = load(directory / (prefab->name + ".json"));
                    self(self, node.children);
                }
            };
            resolve(resolve, document->children);
            entry->second = document;
            return document;
        }
        catch (const std::exception& error)
        {
            documents.erase(entry);
            throw std::runtime_error(source.filename().string() + ": " + error.what());
        }
    }

    void Composition::save(const std::filesystem::path& path) const
    {
        const GtsJsonValue document = GtsJsonValue::Object{{"version", CompositionVersion},
                                                           {"name", name},
                                                           {"placement", writeTransform(placement)},
                                                           {"children", writeChildren(children)}};
        // Only replace the previous file with a document that passes the loader's checks.
        readComposition(document);
        GtsJsonParser::replaceFile(path, document);
    }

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
            validateColliderSource(source, active);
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
        validatePath(path, Resource::Effect);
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
