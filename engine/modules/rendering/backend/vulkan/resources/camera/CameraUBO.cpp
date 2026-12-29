#include "CameraUBO.h"

#include <cstdint>

#include "LightingMath.h"

CameraUBO makeCameraUbo(const glm::mat4&                         view,
                        const glm::mat4&                         proj,
                        const glm::vec3&                         cameraWorldPosition,
                        const gts::rendering::LightingFrameData& lighting)
{
    CameraUBO ubo{};
    ubo.view            = view;
    ubo.proj            = proj;
    ubo.cameraPosition  = {cameraWorldPosition, 1.0f};
    ubo.skyColor        = {lighting.skyColor, 0.0f};
    ubo.groundColor     = {lighting.groundColor, 0.0f};
    ubo.fogColorDensity = {lighting.fogColor, lighting.fogDensity};
    ubo.environmentParameters =
        glm::vec4{gts::rendering::sanitizeEnvironmentIntensity(lighting.environment.intensity),
                  gts::rendering::sanitizeEnvironmentRotation(lighting.environment.rotationRadians),
                  lighting.environment.enabled ? 1.0f : 0.0f,
                  gts::rendering::MaxEnvironmentPrefilterMip};

    for (uint32_t i = 0; i < lighting.directionalCount && i < gts::rendering::MaxDirectionalLights; ++i)
    {
        const auto& light                    = lighting.directional[i];
        ubo.directionalDirectionIntensity[i] = {light.directionToLight, light.intensity};
        ubo.directionalColor[i]              = {light.color, 0.0f};
    }

    if (lighting.pointCount <= CameraUBO::PointCapacity)
    {
        for (uint32_t i = 0; i < lighting.pointCount; ++i)
        {
            const auto& light              = lighting.point[i];
            ubo.pointPositionRange[i]      = {light.position, light.range};
            ubo.pointColorIntensity[i]     = {light.color, light.intensity};
            ubo.pointFalloff[i / 4][i % 4] = light.falloff;
        }
    }

    for (uint32_t i = 0; i < lighting.spotCount && i < gts::rendering::MaxSpotLights; ++i)
    {
        const auto& light             = lighting.spot[i];
        ubo.spotPositionRange[i]      = {light.position, light.range};
        ubo.spotDirectionIntensity[i] = {light.directionFromLight, light.intensity};
        ubo.spotColorInnerCone[i]     = {light.color, light.innerConeCos};
        ubo.spotOuterCone[i]          = {light.outerConeCos, light.falloff, 0.0f, 0.0f};
    }
    ubo.lightingCountsAmbient = {static_cast<float>(lighting.directionalCount),
                                 static_cast<float>(lighting.pointCount),
                                 static_cast<float>(lighting.spotCount),
                                 lighting.ambientIntensity};
    static_assert(gts::rendering::MaxPointShadows == 2, "Match camera.glsl and the point shadow samplers");
    // Wide filtering always uses the full map. Single comparisons carry their resolution divisor.
    const int divisor        = lighting.wideShadowFilter ? 0 : static_cast<int>(lighting.shadowResolutionDivisor);
    ubo.shadowIndices        = {lighting.shadowSpot, lighting.shadowPoints[0], lighting.shadowPoints[1], divisor};
    ubo.shadowViewProjection = lighting.shadowViewProjection;
    return ubo;
}
