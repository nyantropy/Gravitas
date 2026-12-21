#include "CameraUBO.h"

#include <cstdint>

#include "FrustumCuller.h"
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

    uint32_t pointCount = 0;
    if (lighting.pointCount > 0)
    {
        const auto frustum = FrustumCuller::extractPlanesFromMatrix(proj * view);
        for (uint32_t i = 0; i < lighting.pointCount && i < gts::rendering::MaxPointLights; ++i)
        {
            const auto& light = lighting.point[i];
            if (!FrustumCuller::isSphereVisible(frustum, light.position, light.range))
                continue;

            ubo.pointPositionRange[pointCount]               = {light.position, light.range};
            ubo.pointColorIntensity[pointCount]              = {light.color, light.intensity};
            ubo.pointFalloff[pointCount / 4][pointCount % 4] = light.falloff;
            ++pointCount;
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
                                 static_cast<float>(pointCount),
                                 static_cast<float>(lighting.spotCount),
                                 lighting.ambientIntensity};
    ubo.shadowSpot.x          = lighting.shadowSpot;
    ubo.shadowViewProjection  = lighting.shadowViewProjection;
    return ubo;
}
