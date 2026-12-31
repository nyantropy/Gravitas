#pragma once

#include <filesystem>
#include <string>
#include "GlmConfig.h"

namespace gts::assets
{
    struct MaterialResource
    {
        std::string id;
        std::string displayName;
        bool        unlit = false;
        glm::vec4   baseColor{1};
        float       roughness   = 1;
        float       metallic    = 0;
        float       normalScale = 1;
        glm::vec3   emission{};
        float       emissionStrength = 1;
        std::string baseTexture;
        std::string normalTexture;
        std::string metallicRoughnessTexture;
        std::string emissionTexture;
        std::string ramp;
        glm::vec3   rimColor{};
        float       rimPower                                  = 4;
        float       bandOffset                                = 0;
        float       highlightThreshold                        = .97f;
        float       highlightSoftness                         = .015f;
        float       highlightStrength                         = 0;
        bool        operator==(const MaterialResource&) const = default;
    };

    MaterialResource loadMaterial(const std::filesystem::path& path, const std::filesystem::path& resources);
} // namespace gts::assets
