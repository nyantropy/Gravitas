#include "AssetManifest.h"
#include "AssetManifestPaths.h"
#include "GtsJsonParser.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
namespace gts::tools
{
    namespace
    {
        bool fail(std::string* error, const std::string& message)
        {
            if (error != nullptr)
                *error = message;
            return false;
        }

        const GtsJsonValue* requireMember(const GtsJsonValue& object, const std::string& key, std::string* error)
        {
            const GtsJsonValue* value = object.find(key);
            if (value == nullptr)
                fail(error, "missing required manifest field '$." + key + "'");
            return value;
        }

        bool
        readRequiredString(const GtsJsonValue& object, const std::string& key, std::string& value, std::string* error)
        {
            const GtsJsonValue* json = requireMember(object, key, error);
            if (json == nullptr)
                return false;
            if (!json->isString())
                return fail(error, "manifest field '$." + key + "' must be a string");

            value = json->asString();
            if (value.empty())
                return fail(error, "manifest field '$." + key + "' must not be empty");
            return true;
        }

        bool
        readOptionalString(const GtsJsonValue& object, const std::string& key, std::string& value, std::string* error)
        {
            const GtsJsonValue* json = object.find(key);
            if (json == nullptr || json->isNull())
                return true;
            if (!json->isString())
                return fail(error, "manifest field '$." + key + "' must be a string");

            value = json->asString();
            return true;
        }

        bool readVec3Value(const GtsJsonValue& json, const std::string& path, glm::vec3& value, std::string* error)
        {
            if (!json.isArray())
                return fail(error, "manifest field '" + path + "' must be a 3-number array");

            const auto& array = json.asArray();
            if (array.size() != 3u)
                return fail(error, "manifest field '" + path + "' must contain exactly 3 numbers");

            glm::vec3 parsed;
            for (size_t i = 0; i < array.size(); ++i)
            {
                if (!array[i].isNumber())
                    return fail(error, "manifest field '" + path + "' must contain only numbers");
                if (!array[i].tryNumber())
                    return fail(error, "manifest field '" + path + "' must contain finite numbers");
                const auto converted = array[i].tryFloat();
                if (!converted)
                    return fail(error, "manifest field '" + path + "' must contain values that fit in a float");
                parsed[static_cast<glm::length_t>(i)] = *converted;
            }

            value = parsed;
            return true;
        }
        bool failManifest(const std::string& path, const std::string& message, std::string* error)
        {
            return fail(error, "invalid asset manifest '" + path + "': " + message);
        }
        bool resolveManifestRelativeAssetPath(const std::filesystem::path& manifestPath,
                                              const std::string&           sourceValue,
                                              bool                         cookMesh,
                                              std::string&                 resolved,
                                              std::string*                 error)
        {
            if (sourceValue.empty())
            {
                resolved.clear();
                return true;
            }

            std::filesystem::path pathValue(sourceValue);
            if (pathValue.is_absolute())
                return fail(error, "manifest asset paths must be relative: '" + sourceValue + "'");

            std::filesystem::path relative = (pathRelativeToResourceAssets(manifestPath.parent_path())
                                                  .value_or(manifestPath.parent_path().filename()) /
                                              pathValue)
                                                 .lexically_normal();
            if (!relative.empty() && *relative.begin() == "..")
                return fail(error, "manifest asset path escapes resources/assets: '" + sourceValue + "'");

            resolved = relative.generic_string();
            if (cookMesh)
            {
                const auto dot = resolved.find_last_of('.');
                if (dot != std::string::npos)
                {
                    std::string extension = resolved.substr(dot);
                    std::transform(extension.begin(),
                                   extension.end(),
                                   extension.begin(),
                                   [](unsigned char ch)
                                   {
                                       return static_cast<char>(std::tolower(ch));
                                   });
                    if (extension == ".obj" || extension == ".gltf" || extension == ".glb")
                        resolved.replace(dot, std::string::npos, ".gmesh");
                }
            }
            return true;
        }
    } // namespace
    const char* assetMaterialModeName(AssetMaterialMode mode)
    {
        switch (mode)
        {
        case AssetMaterialMode::CookedMeshMaterials:
            return "cooked_mesh_materials";
        case AssetMaterialMode::UnlitTextureOverride:
        default:
            return "unlit_texture_override";
        }
    }

    bool loadAssetManifest(const std::string& path, AssetManifest& manifest, std::string* error)
    {
        std::ifstream file(path);
        if (!file)
            return fail(error, "could not open asset manifest '" + path + "'");
        std::ostringstream buffer;
        buffer << file.rdbuf();
        if (file.bad() || buffer.bad())
            return fail(error, "could not read asset manifest '" + path + "'");
        file.close();
        if (file.fail())
            return fail(error, "could not close asset manifest '" + path + "'");

        GtsJsonValue root;
        std::string  parseError;
        if (!GtsJsonParser::parse(buffer.str(), root, &parseError))
            return fail(error, "invalid JSON in asset manifest '" + path + "': " + parseError);
        if (!root.isObject())
            return failManifest(path, "asset manifest root must be an object", error);

        AssetManifest parsed;
        std::string   manifestError;
        const auto*   version = requireMember(root, "version", &manifestError);
        if (!version)
            return failManifest(path, manifestError, error);
        if (!version->isNumber())
            return failManifest(path, "manifest field '$.version' must be a number", error);
        if (!version->tryNumber())
            return failManifest(path, "manifest field '$.version' must be finite", error);
        const auto versionNumber = version->tryInt32();
        if (!versionNumber)
            return failManifest(path, "manifest field '$.version' must be an in-range integer", error);
        parsed.version = *versionNumber;

        std::string modelValue;
        std::string fallbackTextureValue;
        std::string sourceModelValue;
        std::string materialMode;
        if (!readRequiredString(root, "id", parsed.id, &manifestError) ||
            !readRequiredString(root, "displayName", parsed.displayName, &manifestError) ||
            !readRequiredString(root, "model", modelValue, &manifestError) ||
            !readOptionalString(root, "fallbackTexture", fallbackTextureValue, &manifestError) ||
            !readOptionalString(root, "sourceModel", sourceModelValue, &manifestError) ||
            !readRequiredString(root, "materialMode", materialMode, &manifestError))
            return failManifest(path, manifestError, error);
        if (materialMode == "unlit_texture_override")
            parsed.materialMode = AssetMaterialMode::UnlitTextureOverride;
        else if (materialMode == "cooked_mesh_materials")
            parsed.materialMode = AssetMaterialMode::CookedMeshMaterials;
        else
            return failManifest(path, "unknown asset material mode '" + materialMode + "'", error);

        const auto* scale = requireMember(root, "scale", &manifestError);
        if (!scale || !readVec3Value(*scale, "$.scale", parsed.scale, &manifestError))
            return failManifest(path, manifestError, error);
        const auto* bounds = requireMember(root, "bounds", &manifestError);
        if (!bounds)
            return failManifest(path, manifestError, error);
        if (!bounds->isObject())
            return failManifest(path, "manifest field '$.bounds' must be an object", error);
        const auto* min = requireMember(*bounds, "min", &manifestError);
        if (!min || !readVec3Value(*min, "$.bounds.min", parsed.bounds.min, &manifestError))
            return failManifest(path, manifestError, error);
        const auto* max = requireMember(*bounds, "max", &manifestError);
        if (!max || !readVec3Value(*max, "$.bounds.max", parsed.bounds.max, &manifestError))
            return failManifest(path, manifestError, error);
        if (parsed.bounds.min.x > parsed.bounds.max.x || parsed.bounds.min.y > parsed.bounds.max.y ||
            parsed.bounds.min.z > parsed.bounds.max.z)
            return failManifest(path, "manifest bounds min must not exceed max", error);

        const auto* baseAtGround = requireMember(root, "baseAtGround", &manifestError);
        if (!baseAtGround)
            return failManifest(path, manifestError, error);
        if (!baseAtGround->isBool())
            return failManifest(path, "manifest field '$.baseAtGround' must be a boolean", error);
        parsed.baseAtGround = baseAtGround->asBool();
        if (const auto* preview = root.find("preview"); preview && !preview->isNull())
        {
            if (!preview->isObject())
                return failManifest(path, "manifest field '$.preview' must be an object", error);
            if (const auto* distance = preview->find("cameraDistance"); distance && !distance->isNull())
            {
                if (!distance->isNumber())
                    return failManifest(path, "manifest field '$.cameraDistance' must be a number", error);
                if (!distance->tryNumber())
                    return failManifest(path, "manifest field '$.cameraDistance' must be finite", error);
                const auto converted = distance->tryFloat();
                if (!converted)
                    return failManifest(path, "manifest field '$.cameraDistance' must fit in a float", error);
                parsed.preview.cameraDistance = *converted;
            }
            if (parsed.preview.cameraDistance <= 0.0f)
                return failManifest(path, "manifest field '$.preview.cameraDistance' must be positive", error);
        }
        if (parsed.version != 1)
            return failManifest(path, "unsupported asset manifest version " + std::to_string(parsed.version), error);
        const std::filesystem::path manifestPath(path);
        if (!resolveManifestRelativeAssetPath(manifestPath, modelValue, true, parsed.modelPath, &manifestError) ||
            !resolveManifestRelativeAssetPath(
                manifestPath, fallbackTextureValue, false, parsed.fallbackTexturePath, &manifestError) ||
            !resolveManifestRelativeAssetPath(
                manifestPath, sourceModelValue, false, parsed.sourceModelPath, &manifestError))
            return failManifest(path, manifestError, error);
        if (parsed.modelPath.empty())
            return failManifest(path, "manifest field '$.model' must not be empty", error);
        manifest = std::move(parsed);
        return true;
    }
    AssetManifest loadAssetManifestOrThrow(const std::string& path)
    {
        AssetManifest manifest;
        std::string   error;
        if (!loadAssetManifest(path, manifest, &error))
            throw std::runtime_error(error);
        return manifest;
    }
} // namespace gts::tools
