#include "VisualPrefab.h"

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

namespace gts::rendering
{
    namespace
    {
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
                throw std::runtime_error("Prefab scale cannot be zero");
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
    } // namespace

    VisualPrefab VisualPrefab::load(const std::filesystem::path& path)
    {
        const auto json = GtsJsonParser::loadFile(path);
        const int    version = json.requireInt32("version", {1, 2});
        VisualPrefab prefab;
        prefab.placement = readTransform(json.requireObject("placement"));
        std::unordered_set<std::string> names;
        for (const auto& entry : json.requireArray("parts"))
        {
            auto& part = prefab.parts.emplace_back();
            part.name  = entry.requireNonBlankString("name");
            if (!names.insert(part.name).second)
                throw std::runtime_error("Duplicate prefab part: " + part.name);
            part.manifest = entry.requireNonBlankString("manifest");
            validatePath(part.manifest, Resource::Manifest);
            part.local = readTransform(entry.requireObject("local"));
            if (version == 1 && (entry.find("unlitTint") || entry.find("attachments")))
                throw std::runtime_error("Prefab attachments and unlit tint require version 2");
            if (entry.find("unlitTint"))
            {
                const auto tint = readVector(entry, "unlitTint");
                if (glm::any(glm::lessThan(tint, glm::vec3(0))) || glm::any(glm::greaterThan(tint, glm::vec3(1))))
                    throw std::runtime_error("Prefab tint must be between zero and one");
                part.unlitTint = tint;
            }
            if (!entry.find("attachments"))
                continue;

            std::unordered_set<std::string> attachmentNames;
            for (const auto& item : entry.requireArray("attachments"))
            {
                auto& attachment = part.attachments.emplace_back();
                attachment.name  = item.requireNonBlankString("name");
                if (!attachmentNames.insert(attachment.name).second)
                    throw std::runtime_error("Duplicate attachment: " + attachment.name);
                attachment.local = readTransform(item.requireObject("local"));
                const auto& type = item.requireString("type");
                if (type == "pointLight")
                {
                    auto& light = std::get<PointLightComponent>(attachment.source);
                    light.color = readVector(item, "color");
                    if (glm::any(glm::lessThan(light.color, glm::vec3(0))))
                        throw std::runtime_error("Negative light color");
                    light.intensity    = item.floatOr("intensity", light.intensity, {0});
                    light.range        = item.floatOr("range", light.range, {0});
                    light.falloff      = item.floatOr("falloff", light.falloff, {0, 1});
                    light.priority     = item.int32Or("priority", light.priority);
                    light.castsShadows = item.boolOr("castsShadows", light.castsShadows);
                    light.enabled      = item.boolOr("enabled", light.enabled);
                }
                else if (type == "effect")
                {
                    auto& effect = attachment.source.emplace<VisualPrefabEffect>();
                    effect.path  = item.requireNonBlankString("path");
                    validatePath(effect.path, Resource::Effect);
                    effect.intensityScale   = item.floatOr("intensityScale", effect.intensityScale, {0});
                    effect.emissionStrength = item.floatOr("emissionStrength", effect.emissionStrength, {0});
                    effect.enabled          = item.boolOr("enabled", effect.enabled);
                }
                else
                    throw std::runtime_error("Unknown attachment type: " + type);
            }
        }
        return prefab;
    }

    void VisualPrefab::save(const std::filesystem::path& path) const
    {
        GtsJsonValue::Array entries;
        int                 version = 1;
        for (const auto& part : parts)
        {
            GtsJsonValue::Object entry{
                {"name", part.name}, {"manifest", part.manifest}, {"local", writeTransform(part.local)}};
            if (part.unlitTint || !part.attachments.empty())
                version = 2;
            if (part.unlitTint)
                entry.emplace_back("unlitTint", writeVector(*part.unlitTint));
            GtsJsonValue::Array attachments;
            for (const auto& attachment : part.attachments)
            {
                GtsJsonValue::Object item{{"name", attachment.name}, {"local", writeTransform(attachment.local)}};
                if (const auto* light = std::get_if<PointLightComponent>(&attachment.source))
                {
                    item.emplace_back("type", "pointLight");
                    item.emplace_back("color", writeVector(light->color));
                    item.emplace_back("intensity", light->intensity);
                    item.emplace_back("range", light->range);
                    item.emplace_back("falloff", light->falloff);
                    item.emplace_back("priority", light->priority);
                    item.emplace_back("castsShadows", light->castsShadows);
                    item.emplace_back("enabled", light->enabled);
                }
                else
                {
                    const auto& effect = std::get<VisualPrefabEffect>(attachment.source);
                    item.emplace_back("type", "effect");
                    item.emplace_back("path", effect.path);
                    item.emplace_back("intensityScale", effect.intensityScale);
                    item.emplace_back("emissionStrength", effect.emissionStrength);
                    item.emplace_back("enabled", effect.enabled);
                }
                attachments.emplace_back(std::move(item));
            }
            if (!attachments.empty())
                entry.emplace_back("attachments", std::move(attachments));
            entries.emplace_back(std::move(entry));
        }
        auto temporary = path;
        temporary += ".tmp";
        if (std::filesystem::symlink_status(temporary).type() != std::filesystem::file_type::not_found)
            throw std::runtime_error("Prefab temporary file already exists: " + temporary.string());

        try
        {
            GtsJsonParser::saveFile(temporary,
                                    GtsJsonValue::Object{{"version", version},
                                                         {"placement", writeTransform(placement)},
                                                         {"parts", std::move(entries)}});
            // Only replace the previous file with a document that passes the loader's checks.
            VisualPrefab::load(temporary);
            std::filesystem::rename(temporary, path);
        }
        catch (...)
        {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
    }

    void
    VisualPrefabAttachment::applySource(ECSWorld& world, Entity entity, const std::filesystem::path& assetsRoot) const
    {
        if (const auto* light = std::get_if<PointLightComponent>(&source))
        {
            world.addComponent(entity, *light);
            return;
        }
        const auto& effect = std::get<VisualPrefabEffect>(source);
        validatePath(effect.path, Resource::Effect);
        ParticleEffectComponent component;
        component.effectPath     = (assetsRoot / ".." / "particles" / effect.path).lexically_normal().generic_string();
        component.enabled        = effect.enabled;
        component.intensityScale = effect.intensityScale;
        component.emissionStrength = effect.emissionStrength;
        component.preload(world);
        world.addComponent(entity, component);
    }

    Entity
    VisualPrefabAttachment::instantiate(ECSWorld& world, Entity parent, const std::filesystem::path& assetsRoot) const
    {
        const Entity entity = world.createEntityWith(local);
        try
        {
            applySource(world, entity, assetsRoot);
            transform::attachOwnedChild(world, entity, parent, name);
        }
        catch (...)
        {
            world.destroyEntity(entity);
            throw;
        }
        return entity;
    }

    VisualAsset VisualPrefabPart::prepare(const EcsControllerContext&  context,
                                          const std::filesystem::path& assetsRoot) const
    {
        validatePath(manifest, Resource::Manifest);
        auto definition = assets::loadAssetManifestOrThrow((assetsRoot / manifest).string());
        if (unlitTint && definition.materialMode != assets::AssetMaterialMode::UnlitMeshMaterials)
            definition.materialMode = assets::AssetMaterialMode::UnlitTextureOverride;
        return VisualAsset(context, definition, glm::vec4(unlitTint.value_or(glm::vec3(1)), 1));
    }

    Entity VisualPrefabPart::instantiate(const EcsControllerContext&  context,
                                         Entity                       parent,
                                         const std::filesystem::path& assetsRoot) const
    {
        auto& world = context.world;
        modelInstances(world, context);
        const auto asset = prepare(context, assetsRoot);
        asset.preload(context);
        const Entity entity = asset.instantiate(world, local);
        try
        {
            transform::attachOwnedChild(world, entity, parent, name);
            for (const auto& attachment : attachments)
                attachment.instantiate(world, entity, assetsRoot);
        }
        catch (...)
        {
            world.destroyEntity(entity);
            throw;
        }
        return entity;
    }

    Entity VisualPrefab::instantiate(const EcsControllerContext& context, const std::filesystem::path& assetsRoot) const
    {
        auto&        world = context.world;
        const Entity root  = world.createEntityWith(placement);
        try
        {
            for (const auto& part : parts)
                part.instantiate(context, root, assetsRoot);
        }
        catch (...)
        {
            world.destroyEntity(root);
            throw;
        }
        return root;
    }
} // namespace gts::rendering
