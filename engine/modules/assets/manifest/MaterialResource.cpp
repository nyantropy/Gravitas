#include "AssetCatalog.h"
#include "Uuid.h"
#include "MaterialResource.h"

#include <stdexcept>
#include "GtsJsonParser.h"
#include "RuntimeAssetPolicy.h"

namespace gts::assets
{
    namespace
    {
        void requireInside(const std::filesystem::path& path, const std::filesystem::path& root)
        {
            const auto relative =
                std::filesystem::weakly_canonical(path).lexically_relative(std::filesystem::weakly_canonical(root));
            if (relative.empty() || *relative.begin() == "..")
                throw std::runtime_error("Expected a file under " + root.string() + ": " + path.string());
        }
    } // namespace
    void MaterialResource::validate(const AssetCatalog& catalog) const
    {
        if (!Uuid::valid(id) || displayName.find_first_not_of(" \r\n\t") == std::string::npos)
            throw std::runtime_error("Expected a material UUID and display name");
        for (const auto& texture : surfaceTextures)
        {
            const auto& file = this->*texture.value;
            if (file.empty())
                continue;
            const auto& image = catalog.resolve({AssetKind::Texture, file});
            if ((unlit && texture.value != &MaterialResource::baseTexture) || image.textureRole != texture.role)
                throw std::runtime_error(displayName + ": incompatible " + texture.label + " texture " +
                                         image.displayName);
        }
        const MaterialResource defaults;
        for (auto& parameter : surfaceParameters)
        {
            const auto v = this->*parameter.value;
            if (!(v >= parameter.minimum && v <= parameter.maximum) ||
                ((unlit || (parameter.toon && ramp.empty())) && v != defaults.*parameter.value))
                throw std::runtime_error(id + ": invalid or inactive " + parameter.key);
        }
        for (int i = 0; i < 3; i++)
        {
            if (!(baseColor[i] >= 0 && baseColor[i] <= 1 && emission[i] >= 0 && emission[i] <= 1 && rimColor[i] >= 0 &&
                  rimColor[i] <= 1))
                throw std::runtime_error(id + ": colors must be RGB in [0,1]");
        }
        if ((unlit && emission != defaults.emission) || (ramp.empty() && rimColor != defaults.rimColor))
            throw std::runtime_error(id + ": emission requires lit shading and rim color requires a ramp");
    }
    rendering::MaterialAssetData MaterialResource::cook(const AssetCatalog& catalog) const
    {
        validate(catalog);
        rendering::MaterialAssetData output;
        output.id                 = rendering::stableAssetIdFromLogicalPath("material:" + id);
        output.debugName          = displayName;
        output.shaderFamily       = unlit ? MaterialShaderFamily::Unlit : MaterialShaderFamily::StandardSurface;
        output.baseColor          = glm::vec4(baseColor, 1);
        output.emissiveFactor     = emission;
        output.emissiveStrength   = emissionStrength;
        output.metallic           = metallic;
        output.roughness          = roughness;
        output.normalScale        = normalScale;
        output.rimColor           = rimColor;
        output.rimPower           = rimPower;
        output.bandOffset         = bandOffset;
        output.highlightThreshold = highlightThreshold;
        output.highlightSoftness  = highlightSoftness;
        output.highlightStrength  = highlightStrength;

        const auto bind = [&](const std::string& path, rendering::AssetReference& reference)
        {
            if (path.empty())
                return;
            reference = rendering::AssetReference::fromLogicalPath(
                ("../" + expectedCookedTextureAssetPath(
                             catalog.resolve({AssetKind::Texture, path}).path.lexically_relative(catalog.resources()))
                             .generic_string()));
            output.dependencies.push_back(reference);
        };
        bind(baseTexture, output.baseColorTexture);
        bind(normalTexture, output.normalTexture);
        bind(emissionTexture, output.emissiveTexture);
        bind(metallicRoughnessTexture, output.metallicRoughnessTexture);
        bind(ramp, output.ramp);
        return output;
    }
    void MaterialResource::save(const std::filesystem::path& path, const AssetCatalog& catalog) const
    {
        requireInside(path, catalog.resources() / "materials");
        validate(catalog);
        GtsJsonValue::Object fields{{"version", 2},
                                    {"id", id},
                                    {"displayName", displayName},
                                    {"shader", unlit ? "unlit" : "lit"},
                                    {"baseColor", baseColor},
                                    {"emission", emission},
                                    {"rimColor", rimColor}};
        for (auto& p : surfaceParameters)
            fields.emplace_back(p.key, this->*p.value);
        for (auto& t : surfaceTextures)
            fields.emplace_back(t.key, this->*t.value);
        GtsJsonParser::replaceFile(path, fields);
    }
    MaterialResource loadMaterial(const std::filesystem::path& path, const AssetCatalog& catalog)
    {
        requireInside(path, catalog.resources() / "materials");
        const auto json = GtsJsonParser::loadFile(path);
        if (json.requireInt32("version") != 2)
            throw std::runtime_error("Unsupported material version, expected 2");
        MaterialResource result;
        result.id          = json.requireNonBlankString("id");
        result.displayName = json.requireNonBlankString("displayName");
        const auto& shader = json.requireString("shader");
        result.unlit       = shader == "unlit";
        if (!result.unlit && shader != "lit")
            throw std::runtime_error("Expected lit or unlit material");
        result.baseColor = json.requireVec3("baseColor");
        result.emission  = json.requireVec3("emission");
        result.rimColor  = json.requireVec3("rimColor");
        for (auto& p : surfaceParameters)
            result.*p.value = json.requireFloat(p.key);
        for (auto& t : surfaceTextures)
            result.*t.value = json.requireString(t.key);
        if (json.asObject().size() != 7 + std::size(surfaceParameters) + std::size(surfaceTextures))
            throw std::runtime_error("Unsupported material properties in " + path.string());
        result.validate(catalog);
        return result;
    }
} // namespace gts::assets
