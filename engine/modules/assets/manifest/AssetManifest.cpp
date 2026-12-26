#include "AssetManifest.h"

#include <filesystem>
#include <stdexcept>
#include <string>

#include "AssetManifestPaths.h"
#include "ColliderJson.h"
#include "GtsJsonParser.h"
#include "RuntimeAssetPolicy.h"

namespace gts::assets
{
    namespace
    {
        AssetManifest readManifest(const std::filesystem::path& path, const GtsJsonValue& root)
        {
            AssetManifest parsed;
            parsed.version     = root.requireInt32("version", {2, 2});
            parsed.id          = root.requireNonBlankString("id");
            parsed.displayName = root.requireString("displayName");
            if (parsed.displayName.empty())
                throw std::invalid_argument("Manifest displayName must not be empty");
            if (root.find("model") || root.find("fallbackTexture"))
                throw std::invalid_argument("Use only 'sourceModel' and optional 'baseColorTexture' for asset files");

            const auto& source = root.requireString("sourceModel");
            if (!isRuntimeSourceMeshAssetPath(source) || std::filesystem::path(source).has_parent_path())
                throw std::invalid_argument("sourceModel must name a model file beside the manifest");

            const auto directory =
                pathRelativeToResourceAssets(path.parent_path()).value_or(path.parent_path().filename());
            parsed.sourceModelPath = (directory / source).generic_string();
            if (const auto* texture = root.find("baseColorTexture"); texture && !texture->isNull())
            {
                const auto& name = root.requireString("baseColorTexture");
                if (!name.empty())
                {
                    if (!isRuntimeSourceTextureAssetPath(name) || std::filesystem::path(name).has_parent_path())
                        throw std::invalid_argument("baseColorTexture must name an image beside the manifest");
                    parsed.baseColorTexturePath = (directory / name).generic_string();
                }
            }

            if (const auto* mode = root.find("materialMode"); mode && !mode->isNull())
            {
                const auto& name = root.requireString("materialMode");
                if (name == "unlit_texture_override")
                {
                    if (parsed.baseColorTexturePath.empty())
                        throw std::invalid_argument("unlit_texture_override requires baseColorTexture");
                    parsed.materialMode = AssetMaterialMode::UnlitTextureOverride;
                }
                else if (name == "unlit_mesh_materials")
                    parsed.materialMode = AssetMaterialMode::UnlitMeshMaterials;
                else if (name != "cooked_mesh_materials")
                    throw std::invalid_argument("Unknown asset material mode '" + name + "'");
            }

            parsed.scale       = root.requireVec3("scale");
            const auto& bounds = root.requireObject("bounds");
            parsed.bounds.min  = bounds.requireVec3("min");
            parsed.bounds.max  = bounds.requireVec3("max");
            if (glm::any(glm::greaterThan(parsed.bounds.min, parsed.bounds.max)))
                throw std::invalid_argument("Manifest bounds min must not exceed max");

            parsed.baseAtGround = root.requireBool("baseAtGround");
            if (const auto* preview = root.find("preview"); preview && !preview->isNull())
            {
                const auto& settings = root.requireObject("preview");
                if (const auto* distance = settings.find("cameraDistance"); distance && !distance->isNull())
                {
                    parsed.preview.cameraDistance = settings.requireFloat("cameraDistance");
                    if (parsed.preview.cameraDistance <= 0.0f)
                        throw std::invalid_argument("preview.cameraDistance must be positive");
                }
            }

            if (root.find("colliders"))
                parsed.colliders = physics::readColliders(root, glm::scale(glm::mat4(1), parsed.scale));
            return parsed;
        }
    } // namespace

    std::string AssetManifest::runtimeModelPath() const
    {
        const auto source = std::filesystem::path("resources/assets") / sourceModelPath;
        const auto model  = expectedCookedModelAssetPath(source);
        if (std::filesystem::is_regular_file(model))
            return model.generic_string();

        const auto mesh = expectedCookedMeshAssetPath(source);
        if (std::filesystem::is_regular_file(mesh))
            return mesh.generic_string();

        throw std::runtime_error("Missing cooked asset '" + id + "' for " + source.generic_string());
    }

    bool loadAssetManifest(const std::string& path, AssetManifest& manifest, std::string* error)
    {
        try
        {
            manifest = loadAssetManifestOrThrow(path);
            return true;
        }
        catch (const std::runtime_error& failure)
        {
            if (error)
                *error = failure.what();
            return false;
        }
    }

    AssetManifest loadAssetManifestOrThrow(const std::string& path)
    {
        try
        {
            return readManifest(path, GtsJsonParser::loadFile(path));
        }
        catch (const std::invalid_argument& failure)
        {
            throw std::runtime_error("Invalid asset manifest '" + path + "': " + failure.what());
        }
    }

    void saveAssetColliders(const std::filesystem::path& path, std::span<const physics::ColliderShape> shapes)
    {
        auto root = GtsJsonParser::loadFile(path);
        root.set("colliders", physics::writeColliders(shapes));
        readManifest(path, root);
        GtsJsonParser::replaceFile(path, root);
    }
} // namespace gts::assets
