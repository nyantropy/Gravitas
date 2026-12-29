#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "GlmConfig.h"

namespace gts::rendering
{
    inline constexpr uint32_t MaxDirectionalLights         = 2;
    inline constexpr uint32_t MaxPointLights               = 128;
    inline constexpr uint32_t MaxPointShadows              = 2;
    inline constexpr uint32_t ShadowMapCount               = 1 + MaxPointShadows;
    // Reserve six bits per map. The spotlight uses only the first bit of its slot.
    inline constexpr uint32_t ShadowFaceCount = 6;
    inline constexpr uint32_t ShadowFaceMask  = (1u << ShadowFaceCount) - 1;
    static_assert(ShadowMapCount * ShadowFaceCount <= 32);
    inline constexpr float    ShadowNearPlane              = 0.05f;
    inline constexpr uint32_t MaxSpotLights                = 16;
    inline constexpr float    MaxEnvironmentPrefilterMip   = 5.0f;
    inline constexpr uint32_t EnvironmentCubemapFaceCount  = 6;
    inline constexpr uint32_t EnvironmentPrefilterMipCount = 6;

    enum class EnvironmentCubemapFace : uint32_t
    {
        PositiveX = 0,
        NegativeX = 1,
        PositiveY = 2,
        NegativeY = 3,
        PositiveZ = 4,
        NegativeZ = 5
    };

    struct DirectionalLightFrameData
    {
        // Direction from a shaded point toward the directional light.
        glm::vec3 directionToLight = {0.0f, 0.0f, 1.0f};
        float     intensity        = 0.0f;

        glm::vec3 color   = {1.0f, 1.0f, 1.0f};
        float     padding = 0.0f;

        bool active = false;
    };

    struct PointLightFrameData
    {
        glm::vec3 position = {0.0f, 0.0f, 0.0f};
        float     range    = 1.0f;

        glm::vec3 color     = {1.0f, 1.0f, 1.0f};
        float     intensity = 0.0f;
        float     falloff   = 1.0f;
    };

    struct SpotLightFrameData
    {
        glm::vec3 position = {0.0f, 0.0f, 0.0f};
        float     range    = 1.0f;

        // Direction light rays travel from the spot origin.
        glm::vec3 directionFromLight = {0.0f, 0.0f, -1.0f};
        float     intensity          = 0.0f;

        glm::vec3 color        = {1.0f, 1.0f, 1.0f};
        float     innerConeCos = 0.9063078f;

        float     outerConeCos = 0.8191520f;
        glm::vec3 padding      = {0.0f, 0.0f, 0.0f};
        float     falloff      = 1.0f;
    };

    struct LightingDiagnostics
    {
        uint32_t totalDirectionalLights     = 0;
        uint32_t totalPointLights           = 0;
        uint32_t totalSpotLights            = 0;
        uint32_t totalEnvironmentLights     = 0;
        uint32_t droppedDirectionalLights   = 0;
        uint32_t droppedPointLights         = 0;
        uint32_t culledPointLights          = 0;
        uint32_t droppedSpotLights          = 0;
        uint32_t droppedEnvironmentLights   = 0;
        uint32_t sanitizedLights            = 0;
        uint32_t sanitizedEnvironmentLights = 0;
    };

    struct EnvironmentFrameData
    {
        // Empty path means the backend should use built-in neutral fallback resources.
        std::string environmentPath;
        float       intensity       = 0.0f;
        float       rotationRadians = 0.0f;
        bool        enabled         = false;
    };

    struct LightingFrameData
    {
        std::array<DirectionalLightFrameData, MaxDirectionalLights> directional{};
        std::array<PointLightFrameData, MaxPointLights>             point{};
        std::array<SpotLightFrameData, MaxSpotLights>               spot{};

        uint32_t directionalCount = 0;
        uint32_t pointCount       = 0;
        uint32_t spotCount        = 0;
        float    ambientIntensity = 0.12f;

        glm::vec3 skyColor{1.0f};
        glm::vec3 groundColor{1.0f};
        float     exposureEV = 0.0f;
        glm::vec3 fogColor{0.0f};
        float     fogDensity    = 0.0f;
        float     bloomStrength = 0.0f;

        // Keep the depth viewport and receiver sampling on the same part of each atlas.
        uint32_t shadowResolutionDivisor = 1;
        bool     wideShadowFilter = false;
        std::array<int32_t, MaxPointShadows> shadowPoints{-1, -1};
        glm::vec4                            pointShadowVolume(uint32_t slot) const;

        int32_t   shadowSpot = -1;
        glm::mat4 shadowViewProjection{1.0f};

        EnvironmentFrameData environment{};
        LightingDiagnostics  diagnostics{};
    };

    LightingFrameData defaultLightingFrameData();
} // namespace gts::rendering
