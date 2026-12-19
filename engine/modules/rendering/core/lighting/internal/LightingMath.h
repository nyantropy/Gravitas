#pragma once

#include "LightingFrameData.h"

namespace gts::rendering
{
    inline constexpr float MinLightRange            = 0.01f;
    inline constexpr float MinConeSeparationRadians = 0.001f;
    inline constexpr float PbrPi                    = 3.14159265358979323846f;
    inline constexpr float PbrEpsilon               = 1.0e-5f;

    glm::vec3 safeLightingNormalize(const glm::vec3& value, const glm::vec3& fallback);

    float saturateLighting(float value);

    float sanitizeLightIntensity(float intensity);

    float sanitizeLightRange(float range);

    glm::vec3 sanitizeLightColor(const glm::vec3& color);

    void sanitizeSpotConeAngles(float authoredInner, float authoredOuter, float& sanitizedInner, float& sanitizedOuter);

    float sanitizeEnvironmentIntensity(float intensity);

    float sanitizeEnvironmentRotation(float rotationRadians);

    glm::vec2 equirectangularUvForDirection(const glm::vec3& direction);

    glm::vec3 cubemapDirectionForFaceUv(EnvironmentCubemapFace face, float u, float v);

    float geometrySchlickGGX(float nDot, float roughness);

    float geometrySmith(float nDotV, float nDotL, float roughness);
} // namespace gts::rendering
