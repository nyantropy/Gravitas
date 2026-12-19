#include "LightingMath.h"

#include <algorithm>
#include <cmath>

#include "MaterialTypes.h"

namespace gts::rendering
{
    glm::vec3 safeLightingNormalize(const glm::vec3& value, const glm::vec3& fallback)
    {
        const float lengthSquared = glm::dot(value, value);
        if (lengthSquared <= 1.0e-12f || !std::isfinite(lengthSquared))
            return fallback;

        const glm::vec3 normalized = value * (1.0f / std::sqrt(lengthSquared));
        if (!std::isfinite(normalized.x) || !std::isfinite(normalized.y) || !std::isfinite(normalized.z))
        {
            return fallback;
        }

        return normalized;
    }

    float saturateLighting(float value)
    {
        if (!std::isfinite(value))
            return 0.0f;
        return std::clamp(value, 0.0f, 1.0f);
    }

    float sanitizeLightIntensity(float intensity)
    {
        if (!std::isfinite(intensity))
            return 0.0f;
        return std::max(0.0f, intensity);
    }

    float sanitizeLightRange(float range)
    {
        if (!std::isfinite(range))
            return 1.0f;
        return std::max(MinLightRange, range);
    }

    glm::vec3 sanitizeLightColor(const glm::vec3& color)
    {
        return {std::isfinite(color.x) ? std::max(0.0f, color.x) : 0.0f,
                std::isfinite(color.y) ? std::max(0.0f, color.y) : 0.0f,
                std::isfinite(color.z) ? std::max(0.0f, color.z) : 0.0f};
    }

    void sanitizeSpotConeAngles(float authoredInner, float authoredOuter, float& sanitizedInner, float& sanitizedOuter)
    {
        constexpr float MaxCone = PbrPi - 0.001f;
        sanitizedInner          = std::isfinite(authoredInner) ? std::clamp(authoredInner, 0.0f, MaxCone) : 0.43633232f;
        sanitizedOuter          = std::isfinite(authoredOuter) ? std::clamp(authoredOuter, 0.0f, MaxCone) : 0.61086524f;
        if (sanitizedOuter < sanitizedInner + MinConeSeparationRadians)
            sanitizedOuter = std::min(MaxCone, sanitizedInner + MinConeSeparationRadians);
    }

    float sanitizeEnvironmentIntensity(float intensity)
    {
        return sanitizeLightIntensity(intensity);
    }

    float sanitizeEnvironmentRotation(float rotationRadians)
    {
        return std::isfinite(rotationRadians) ? rotationRadians : 0.0f;
    }

    glm::vec2 equirectangularUvForDirection(const glm::vec3& direction)
    {
        const glm::vec3 d = safeLightingNormalize(direction, {0.0f, 0.0f, 1.0f});
        const float     u = std::atan2(d.z, d.x) / (2.0f * PbrPi) + 0.5f;
        const float     v = std::acos(std::clamp(d.y, -1.0f, 1.0f)) / PbrPi;
        return {u, v};
    }

    glm::vec3 cubemapDirectionForFaceUv(EnvironmentCubemapFace face, float u, float v)
    {
        const float x = 2.0f * saturateLighting(u) - 1.0f;
        const float y = 2.0f * saturateLighting(v) - 1.0f;
        switch (face)
        {
        case EnvironmentCubemapFace::PositiveX:
            return safeLightingNormalize({1.0f, -y, -x}, {1.0f, 0.0f, 0.0f});
        case EnvironmentCubemapFace::NegativeX:
            return safeLightingNormalize({-1.0f, -y, x}, {-1.0f, 0.0f, 0.0f});
        case EnvironmentCubemapFace::PositiveY:
            return safeLightingNormalize({x, 1.0f, y}, {0.0f, 1.0f, 0.0f});
        case EnvironmentCubemapFace::NegativeY:
            return safeLightingNormalize({x, -1.0f, -y}, {0.0f, -1.0f, 0.0f});
        case EnvironmentCubemapFace::PositiveZ:
            return safeLightingNormalize({x, -y, 1.0f}, {0.0f, 0.0f, 1.0f});
        case EnvironmentCubemapFace::NegativeZ:
            return safeLightingNormalize({-x, -y, -1.0f}, {0.0f, 0.0f, -1.0f});
        }
        return {0.0f, 0.0f, 1.0f};
    }

    float geometrySchlickGGX(float nDot, float roughness)
    {
        const float clampedNDot      = saturateLighting(nDot);
        const float clampedRoughness = sanitizeMaterialRoughness(roughness);
        const float r                = clampedRoughness + 1.0f;
        const float k                = (r * r) / 8.0f;
        return clampedNDot / std::max(clampedNDot * (1.0f - k) + k, PbrEpsilon);
    }

    float geometrySmith(float nDotV, float nDotL, float roughness)
    {
        return geometrySchlickGGX(nDotV, roughness) * geometrySchlickGGX(nDotL, roughness);
    }
} // namespace gts::rendering
