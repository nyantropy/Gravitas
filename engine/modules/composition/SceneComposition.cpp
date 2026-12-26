#include "SceneComposition.h"

#include <cmath>
#include <stdexcept>
#include <system_error>
#include <unordered_set>
#include <utility>

#include "AssetManifest.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "GtsJsonParser.h"
#include "GtsModels.h"
#include "ParticleEffectComponent.h"
#include "TransformHierarchyHelpers.h"
#include "VisualAsset.h"

namespace gts::scene
{
    namespace
    {
        constexpr int CompositionVersion = 3;

        glm::vec3 readVector(const GtsJsonValue& value, const char* field)
        {
            const auto& items = value.requireArray(field, 3);
            if (items.size() != 3)
                throw std::runtime_error(std::string(field) + " requires three numbers");
            glm::vec3 vector;
            for (int i = 0; i < 3; ++i)
            {
                const auto number = items[i].tryFloat();
                if (!number || !std::isfinite(*number))
                    throw std::runtime_error(std::string("Invalid number in ") + field);
                vector[i] = *number;
            }
            return vector;
        }

        TransformComponent readTransform(const GtsJsonValue& value)
        {
            TransformComponent transform;
            transform.position = readVector(value, "position");
            transform.rotation = readVector(value, "rotation");
            transform.scale    = readVector(value, "scale");
            if (glm::any(glm::equal(transform.scale, glm::vec3(0))))
                throw std::runtime_error("Composition scale cannot be zero");
            return transform;
        }

        GtsJsonValue writeVector(const glm::vec3& vector)
        {
            return GtsJsonValue::Array{vector.x, vector.y, vector.z};
        }

        GtsJsonValue writeTransform(const TransformComponent& transform)
        {
            return GtsJsonValue::Object{{"position", writeVector(transform.position)},
                                        {"rotation", writeVector(transform.rotation)},
                                        {"scale", writeVector(transform.scale)}};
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

        std::vector<Node> readChildren(const GtsJsonValue& parent)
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
                    visual.unlit = entry.find("unlitTint") != nullptr;
                    if (visual.unlit && entry.find("tint"))
                        throw std::runtime_error("Specify either tint or unlitTint for a visual");
                    if (visual.unlit || entry.find("tint"))
                    {
                        visual.tint = readVector(entry, visual.unlit ? "unlitTint" : "tint");
                        if (glm::any(glm::lessThan(visual.tint, glm::vec3(0))) ||
                            glm::any(glm::greaterThan(visual.tint, glm::vec3(1))))
                            throw std::runtime_error("Visual tint must be between zero and one");
                    }
                }
                else if (type == "pointLight")
                {
                    auto& light = node.source.emplace<PointLightComponent>();
                    light.color = readVector(entry, "color");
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
                else if (type != "group")
                    throw std::runtime_error("Unknown composition node type: " + type);

                if (entry.find("children"))
                    node.children = readChildren(entry);
            }
            return nodes;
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
                    if (visual->unlit || visual->tint != glm::vec3(1))
                        entry.emplace_back(visual->unlit ? "unlitTint" : "tint", writeVector(visual->tint));
                }
                else if (const auto* light = std::get_if<PointLightComponent>(&node.source))
                {
                    entry.emplace_back("type", "pointLight");
                    entry.emplace_back("color", writeVector(light->color));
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
                else
                    entry.emplace_back("type", "group");
                if (!node.children.empty())
                    entry.emplace_back("children", writeChildren(node.children));
                entries.emplace_back(std::move(entry));
            }
            return entries;
        }
    } // namespace

    Composition Composition::load(const std::filesystem::path& path)
    {
        const auto json = GtsJsonParser::loadFile(path);
        json.requireInt32("version", {CompositionVersion, CompositionVersion});
        return {readTransform(json.requireObject("placement")), readChildren(json)};
    }

    void Composition::save(const std::filesystem::path& path) const
    {
        auto temporary = path;
        temporary += ".tmp";
        if (std::filesystem::symlink_status(temporary).type() != std::filesystem::file_type::not_found)
            throw std::runtime_error("Composition temporary file already exists: " + temporary.string());

        try
        {
            GtsJsonParser::saveFile(temporary,
                                    GtsJsonValue::Object{{"version", CompositionVersion},
                                                         {"placement", writeTransform(placement)},
                                                         {"children", writeChildren(children)}});
            // Only replace the previous file with a document that passes the loader's checks.
            Composition::load(temporary);
            std::filesystem::rename(temporary, path);
        }
        catch (...)
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
    }

    rendering::VisualAsset Visual::prepare(const EcsControllerContext&  context,
                                           const std::filesystem::path& assetsRoot) const
    {
        validatePath(manifest, Resource::Manifest);
        const auto definition = assets::loadAssetManifestOrThrow((assetsRoot / manifest).string());
        return rendering::VisualAsset(context, definition, glm::vec4(tint, 1), unlit);
    }

    Entity Visual::instantiate(const EcsControllerContext&  context,
                               const TransformComponent&    local,
                               const std::filesystem::path& assetsRoot) const
    {
        modelInstances(context.world, context);
        const auto asset = prepare(context, assetsRoot);
        asset.preload(context);
        return asset.instantiate(context.world, local);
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
        auto&  world = context.world;
        Entity entity;
        if (const auto* visual = std::get_if<Visual>(&source))
            entity = visual->instantiate(context, local, assetsRoot);
        else
            entity = world.createEntityWith(local);

        try
        {
            if (const auto* light = std::get_if<PointLightComponent>(&source))
                world.addComponent(entity, *light);
            else if (const auto* effect = std::get_if<Effect>(&source))
                effect->apply(world, entity, assetsRoot);
            transform::attachOwnedChild(world, entity, parent, name);
            for (const auto& child : children)
                child.instantiate(context, entity, assetsRoot);
        }
        catch (...)
        {
            world.destroyEntity(entity);
            throw;
        }
        return entity;
    }

    Entity Composition::instantiate(const EcsControllerContext& context, const std::filesystem::path& assetsRoot) const
    {
        auto&        world = context.world;
        const Entity root  = world.createEntityWith(placement);
        try
        {
            for (const auto& child : children)
                child.instantiate(context, root, assetsRoot);
        }
        catch (...)
        {
            world.destroyEntity(root);
            throw;
        }
        return root;
    }
} // namespace gts::scene
