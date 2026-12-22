#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "GlmConfig.h"

class ECSWorld;

// Attach to a transformed entity to play the complete file, including future layers.
struct ParticleEffectComponent
{
    std::string             effectPath;
    bool                    enabled          = true;
    float                   intensityScale   = 1.0f;
    float                   emissionStrength = 1.0f;
    std::optional<uint32_t> randomSeed{};

    // Instance overrides for effects driven by scene state. Empty values use the authored layer.
    std::optional<float>     intensityOverride{};
    std::optional<glm::vec4> tintOverride{};
    std::optional<glm::vec3> velocityOverride{};

    // Scale the spawn volume and continuous rate without stretching trajectories or changing opacity.
    glm::vec3 boxExtentsScale{1.0f};
    float     emissionRateScale = 1.0f;

    void preload(ECSWorld& world) const;
};
