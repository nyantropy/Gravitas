#pragma once

#include "GlmConfig.h"

// Optional world singleton. Linear tints multiply the existing fallback ambient intensity.
// Exposure is in stops and applies only to HDR scene color, before UI composition.
struct SceneLightingComponent
{
    glm::vec3 skyColor{1.0f};
    glm::vec3 groundColor{1.0f};
    float     exposureEV = 0.0f;
    glm::vec3 fogColor{0.0f};
    float     fogDensity    = 0.0f;
    float     bloomStrength = 0.0f;
    // Used when no active directional light supplies ambient intensity.
    float ambientIntensity = 0.12f;
};
