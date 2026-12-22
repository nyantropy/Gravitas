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

        void validateManifestPath(const std::string& manifest)
        {
            const std::filesystem::path path(manifest);
            if (manifest.find_first_of(":\\") != std::string::npos || manifest.find('\0') != std::string::npos ||
                path.has_root_path() || path.filename() != "asset.json" || path.lexically_normal() != path ||
                *path.begin() == "..")
                throw std::runtime_error("Expected an asset.json path relative to the assets directory");
        }
    } // namespace

    VisualPrefab VisualPrefab::load(const std::filesystem::path& path)
    {
        const auto json = GtsJsonParser::loadFile(path);
        json.requireInt32("version", {1, 1});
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
            validateManifestPath(part.manifest);
            part.local = readTransform(entry.requireObject("local"));
        }
        return prefab;
    }

    void VisualPrefab::save(const std::filesystem::path& path) const
    {
        GtsJsonValue::Array entries;
        for (const auto& part : parts)
            entries.emplace_back(GtsJsonValue::Object{
                {"name", part.name}, {"manifest", part.manifest}, {"local", writeTransform(part.local)}});
        auto temporary = path;
        temporary += ".tmp";
        if (std::filesystem::symlink_status(temporary).type() != std::filesystem::file_type::not_found)
            throw std::runtime_error("Prefab temporary file already exists: " + temporary.string());

        try
        {
            GtsJsonParser::saveFile(temporary,
                                    GtsJsonValue::Object{{"version", 1},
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

    Entity VisualPrefabPart::instantiate(const EcsControllerContext&  context,
                                         Entity                       parent,
                                         const std::filesystem::path& assetsRoot) const
    {
        validateManifestPath(manifest);
        const auto definition = tools::loadAssetManifestOrThrow((assetsRoot / manifest).string());
        auto&      world      = context.world;
        modelInstances(world, context);
        const VisualAsset asset(context, definition);
        asset.preload(context);
        const Entity entity = asset.instantiate(world, local);
        try
        {
            transform::attachOwnedChild(world, entity, parent, name);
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
