#pragma once
#include "GlmConfig.h"

struct WaterSurface
{
    glm::vec2 flowVelocity{0.0f};
    float     displacement = 0.0f;
    float     turbulence   = 0.2f;
    glm::vec3 deepColor{0.01f, 0.08f, 0.12f};
    float     absorption = 1.0f;
    float     refraction = 0.012f;
    float     foam       = 0.0f;

    bool operator==(const WaterSurface&) const = default;
};
