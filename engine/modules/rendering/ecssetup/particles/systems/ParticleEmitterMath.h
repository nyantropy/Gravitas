#pragma once

#include <cstdint>

#include "ParticleEmitterComponent.h"
#include "ParticleEmitterRuntimeComponent.h"

struct ParticleEmitterMath
{
    static constexpr float Pi = 3.14159265358979323846f;

    static uint32_t nextRandom(uint32_t& state);

    static float random01(uint32_t& state);

    static float randomRange(uint32_t& state, float minValue, float maxValue);

    static glm::vec3 randomUnitVector(uint32_t& state);

    static glm::vec3 randomInDisc(uint32_t& state, float minRadius, float maxRadius);

    static glm::vec3 sampleShape(const ParticleEmitterComponent& emitter, uint32_t& rng);

    static glm::vec3 radialDirection(const glm::vec3& localPosition);

    static glm::vec3 tangentDirection(const glm::vec3& radial);

    static glm::vec3 rgbToHsv(const glm::vec3& rgb);

    static glm::vec3 hsvToRgb(const glm::vec3& hsv);

    static glm::vec4
    applyColorVariation(const glm::vec4& color, float hueVariation, float valueVariation, uint32_t& rng);

    static float evaluateFloatCurve(const ParticleFloatCurve& curve, float t, float fallback);

    static glm::vec4 evaluateColorCurve(const ParticleColorCurve& curve, float t);

    static glm::vec4
    computeFlipbookUv(const ParticleEmitterComponent& emitter, const ParticleState& particle, float normalizedAge);
};
