#pragma once

#include <filesystem>
#include <string>
#include "GlmConfig.h"
#include "AssetTypes.h"

namespace gts::assets
{
    class AssetCatalog;
    struct MaterialResource
    {
        std::string                  id;
        std::string                  displayName;
        bool                         unlit = false;
        glm::vec3                    baseColor{1};
        float                        roughness   = 1;
        float                        metallic    = 0;
        float                        normalScale = 1;
        glm::vec3                    emission{};
        float                        emissionStrength = 1;
        std::string                  baseTexture;
        std::string                  normalTexture;
        std::string                  metallicRoughnessTexture;
        std::string                  emissionTexture;
        std::string                  ramp;
        glm::vec3                    rimColor{};
        float                        rimPower           = 4;
        float                        bandOffset         = 0;
        float                        highlightThreshold = .97f;
        float                        highlightSoftness  = .015f;
        float                        highlightStrength  = 0;
        rendering::MaterialAssetData cook(const AssetCatalog& catalog) const;
        void                         validate(const AssetCatalog& catalog) const;
        void                         save(const std::filesystem::path& path, const AssetCatalog& catalog) const;
        bool                         operator==(const MaterialResource&) const = default;
    };

    struct SurfaceParameter
    {
        const char* key;
        const char* label;
        float MaterialResource::* value;
        float                     minimum;
        float                     maximum;
        bool                      toon = false;
    };
    inline constexpr SurfaceParameter surfaceParameters[]{
        {"roughness", "Roughness", &MaterialResource::roughness, .04f, 1},
        {"metallic", "Metallic", &MaterialResource::metallic, 0, 1},
        {"normalScale", "Normal scale", &MaterialResource::normalScale, 0, 16},
        {"emissionStrength", "Emission strength", &MaterialResource::emissionStrength, 0, 10000},
        {"rimPower", "Rim power", &MaterialResource::rimPower, .1f, 64, true},
        {"bandOffset", "Band offset", &MaterialResource::bandOffset, -1, 1, true},
        {"highlightThreshold", "Highlight threshold", &MaterialResource::highlightThreshold, 0, 1, true},
        {"highlightSoftness", "Highlight softness", &MaterialResource::highlightSoftness, .001f, 1, true},
        {"highlightStrength", "Highlight strength", &MaterialResource::highlightStrength, 0, 10000, true}};
    struct SurfaceTexture
    {
        const char* key;
        const char* label;
        std::string MaterialResource::* value;
        const char*                     role;
    };
    inline constexpr SurfaceTexture surfaceTextures[]{
        {"baseTexture", "Base texture", &MaterialResource::baseTexture, "base-color"},
        {"normalTexture", "Normal map", &MaterialResource::normalTexture, "normal"},
        {"metallicRoughnessTexture",
         "Metallic / roughness",
         &MaterialResource::metallicRoughnessTexture,
         "metallic-roughness"},
        {"emissionTexture", "Emission map", &MaterialResource::emissionTexture, "emissive"},
        {"ramp", "Toon ramp", &MaterialResource::ramp, "ramp"}};
    MaterialResource loadMaterial(const std::filesystem::path& path, const AssetCatalog& catalog);
} // namespace gts::assets
