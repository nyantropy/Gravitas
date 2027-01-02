#pragma once

#include "GlmConfig.h"
#include "LightingFrameData.h"

struct CameraUBO
{
    // Match camera.glsl. Larger lists use PointLightGrid without changing the selection budget.
    static constexpr uint32_t PointCapacity = 16;

    alignas(16) glm::mat4 view;
    alignas(16) glm::mat4 proj;
    alignas(16) glm::vec4 cameraPosition;
    // x/y/z = directional/point/spot counts, w = ambient intensity.
    alignas(16) glm::vec4 lightingCountsAmbient;
    // x = environment intensity, y = world-up rotation radians, z = enabled.
    alignas(16) glm::vec4 environmentParameters;
    // Each CameraUBO shader block stores a separate vec4 array for each light property.
    alignas(16) glm::vec4 directionalDirectionIntensity[gts::rendering::MaxDirectionalLights];
    alignas(16) glm::vec4 directionalColor[gts::rendering::MaxDirectionalLights];
    alignas(16) glm::vec4 pointPositionRange[PointCapacity];
    alignas(16) glm::vec4 pointColorIntensity[PointCapacity];
    alignas(16) glm::vec4 spotPositionRange[gts::rendering::MaxSpotLights];
    alignas(16) glm::vec4 spotDirectionIntensity[gts::rendering::MaxSpotLights];
    alignas(16) glm::vec4 spotColorInnerCone[gts::rendering::MaxSpotLights];
    // x = outer cone cosine, y = distance falloff.
    alignas(16) glm::vec4 spotOuterCone[gts::rendering::MaxSpotLights];
    alignas(16) glm::vec4 skyColor;
    alignas(16) glm::vec4 groundColor;
    alignas(16) glm::vec4 fogColorDensity;
    alignas(16) glm::vec4 pointFalloff[(PointCapacity + 3) / 4];
    alignas(16) glm::mat4 shadowViewProjection{1.0f};
    alignas(16) glm::ivec4 shadowIndices{-1};
    alignas(16) glm::vec4 heightClip{-1.e30f,1.e30f,0,0};
};

CameraUBO makeCameraUbo(const glm::mat4&                         view,
                        const glm::mat4&                         proj,
                        const glm::vec3&                         cameraWorldPosition,
                        const gts::rendering::LightingFrameData& lighting);
