#include "LightExtraction.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "DirectionalLightComponent.h"
#include "ECSWorld.h"
#include "FrustumCuller.h"
#include "EnvironmentLightComponent.h"
#include "LightingFrameData.h"
#include "LightingMath.h"
#include "GlmConfig.h"
#include "PointLightComponent.h"
#include "SpotLightComponent.h"
#include "SceneLightingComponent.h"
#include "WorldTransformComponent.h"

namespace gts::rendering
{
    namespace
    {
        glm::vec3 positionFromWorldMatrix(const glm::mat4& worldMatrix)
        {
            return glm::vec3(worldMatrix[3]);
        }

        glm::vec3 directionToLightFromWorldMatrix(const glm::mat4& worldMatrix)
        {
            // Local -Z is the direction light rays travel. Shading uses the
            // opposite vector: direction from the surface point toward the light.
            return safeLightingNormalize(glm::vec3(worldMatrix[2]), {0.0f, 0.0f, 1.0f});
        }

        glm::mat4 resolvedLightWorldMatrix(ECSWorld& world, Entity entity)
        {
            return world.hasComponent<WorldTransformComponent>(entity)
                       ? world.getComponent<WorldTransformComponent>(entity).matrix
                       : glm::mat4(1.0f);
        }

        bool directionalLightRequiresSanitization(const DirectionalLightComponent& light)
        {
            return light.intensity < 0.0f || !std::isfinite(light.intensity) || light.ambientIntensity < 0.0f ||
                   !std::isfinite(light.ambientIntensity) || light.color.x < 0.0f || light.color.y < 0.0f ||
                   light.color.z < 0.0f || !std::isfinite(light.color.x) || !std::isfinite(light.color.y) ||
                   !std::isfinite(light.color.z);
        }

        float sanitizeFalloff(const float falloff)
        {
            return std::isfinite(falloff) ? std::clamp(falloff, 0.0f, 1.0f) : 1.0f;
        }

        bool localLightRequiresSanitization(const auto& light)
        {
            return light.falloff != sanitizeFalloff(light.falloff) || light.range != sanitizeLightRange(light.range) ||
                   light.intensity != sanitizeLightIntensity(light.intensity) ||
                   light.color != sanitizeLightColor(light.color);
        }

        bool spotLightRequiresSanitization(const SpotLightComponent& light)
        {
            float innerAngle = 0.0f;
            float outerAngle = 0.0f;
            sanitizeSpotConeAngles(light.innerConeAngle, light.outerConeAngle, innerAngle, outerAngle);
            return localLightRequiresSanitization(light) || !std::isfinite(light.innerConeAngle) ||
                   !std::isfinite(light.outerConeAngle) || std::abs(innerAngle - light.innerConeAngle) > 1.0e-6f ||
                   std::abs(outerAngle - light.outerConeAngle) > 1.0e-6f;
        }

        bool environmentLightRequiresSanitization(const EnvironmentLightComponent& environment)
        {
            return environment.intensity < 0.0f || !std::isfinite(environment.intensity) ||
                   !std::isfinite(environment.rotationRadians);
        }

    } // namespace
    LightingFrameData extractLightingFrameData(ECSWorld&               world,
                                               const glm::vec3&        activeCameraPosition,
                                               const FrustumPlanes&    frustum,
                                               const LightingSettings& settings)
    {
        struct RankedDirectional
        {
            Entity entity;
            int    priority = 0;
        };

        struct RankedLocal
        {
            Entity entity;
            int    priority        = 0;
            float  distanceSquared = 0.0f;
        };

        struct RankedEnvironment
        {
            Entity entity;
            int    priority = 0;
        };

        LightingFrameData              frame = defaultLightingFrameData();
        std::vector<RankedDirectional> directionalCandidates;
        std::vector<RankedLocal>       pointCandidates;
        std::vector<RankedLocal>       spotCandidates;
        std::vector<RankedEnvironment> environmentCandidates;

        if (world.hasAny<SceneLightingComponent>())
        {
            const auto& scene      = world.getSingleton<SceneLightingComponent>();
            frame.ambientIntensity = sanitizeLightIntensity(scene.ambientIntensity);
            frame.skyColor         = sanitizeLightColor(scene.skyColor);
            frame.groundColor      = sanitizeLightColor(scene.groundColor);
            frame.exposureEV    = std::isfinite(scene.exposureEV) ? std::clamp(scene.exposureEV, -10.0f, 10.0f) : 0.0f;
            frame.fogColor      = sanitizeLightColor(scene.fogColor);
            frame.fogDensity    = sanitizeLightIntensity(scene.fogDensity);
            if (settings.bloomEnabled)
                frame.bloomStrength = sanitizeLightIntensity(scene.bloomStrength);
        }

        for (Entity entity : world.getAllEntitiesWith<DirectionalLightComponent>())
        {
            frame.diagnostics.totalDirectionalLights += 1;
            const DirectionalLightComponent& light = world.getComponent<DirectionalLightComponent>(entity);
            if (directionalLightRequiresSanitization(light))
                frame.diagnostics.sanitizedLights += 1;
            if (!light.enabled || !light.active)
                continue;

            directionalCandidates.push_back({entity, light.priority});
        }

        for (Entity entity : world.getAllEntitiesWith<PointLightComponent>())
        {
            frame.diagnostics.totalPointLights += 1;
            const PointLightComponent& light = world.getComponent<PointLightComponent>(entity);
            if (localLightRequiresSanitization(light))
                frame.diagnostics.sanitizedLights += 1;
            if (!light.enabled)
                continue;

            const glm::vec3 position = positionFromWorldMatrix(resolvedLightWorldMatrix(world, entity));
            if (!FrustumCuller::isSphereVisible(frustum, position, sanitizeLightRange(light.range)))
            {
                ++frame.diagnostics.culledPointLights;
                continue;
            }
            pointCandidates.push_back(
                {entity, light.priority, glm::dot(position - activeCameraPosition, position - activeCameraPosition)});
        }

        for (Entity entity : world.getAllEntitiesWith<SpotLightComponent>())
        {
            frame.diagnostics.totalSpotLights += 1;
            const SpotLightComponent& light = world.getComponent<SpotLightComponent>(entity);
            if (spotLightRequiresSanitization(light))
                frame.diagnostics.sanitizedLights += 1;
            if (!light.enabled)
                continue;

            const glm::vec3 position = positionFromWorldMatrix(resolvedLightWorldMatrix(world, entity));
            spotCandidates.push_back(
                {entity, light.priority, glm::dot(position - activeCameraPosition, position - activeCameraPosition)});
        }

        for (Entity entity : world.getAllEntitiesWith<EnvironmentLightComponent>())
        {
            frame.diagnostics.totalEnvironmentLights += 1;
            const EnvironmentLightComponent& environment = world.getComponent<EnvironmentLightComponent>(entity);
            if (environmentLightRequiresSanitization(environment))
                frame.diagnostics.sanitizedEnvironmentLights += 1;
            if (!environment.enabled)
                continue;

            environmentCandidates.push_back({entity, environment.priority});
        }

        std::sort(directionalCandidates.begin(),
                  directionalCandidates.end(),
                  [](const RankedDirectional& lhs, const RankedDirectional& rhs)
                  {
                      if (lhs.priority != rhs.priority)
                          return lhs.priority > rhs.priority;
                      return lhs.entity.id < rhs.entity.id;
                  });

        auto localLightLess = [](const RankedLocal& lhs, const RankedLocal& rhs)
        {
            if (lhs.priority != rhs.priority)
                return lhs.priority > rhs.priority;
            if (lhs.distanceSquared != rhs.distanceSquared)
                return lhs.distanceSquared < rhs.distanceSquared;
            return lhs.entity.id < rhs.entity.id;
        };
        std::sort(pointCandidates.begin(), pointCandidates.end(), localLightLess);
        std::sort(spotCandidates.begin(), spotCandidates.end(), localLightLess);
        std::sort(environmentCandidates.begin(),
                  environmentCandidates.end(),
                  [](const RankedEnvironment& lhs, const RankedEnvironment& rhs)
                  {
                      if (lhs.priority != rhs.priority)
                          return lhs.priority > rhs.priority;
                      return lhs.entity.id < rhs.entity.id;
                  });

        frame.directionalCount =
            std::min<uint32_t>(static_cast<uint32_t>(directionalCandidates.size()), MaxDirectionalLights);
        frame.pointCount = std::min<uint32_t>(static_cast<uint32_t>(pointCandidates.size()), MaxPointLights);
        frame.spotCount  = std::min<uint32_t>(static_cast<uint32_t>(spotCandidates.size()), MaxSpotLights);
        frame.diagnostics.droppedDirectionalLights =
            static_cast<uint32_t>(directionalCandidates.size()) - frame.directionalCount;
        frame.diagnostics.droppedPointLights = static_cast<uint32_t>(pointCandidates.size()) - frame.pointCount;
        frame.diagnostics.droppedSpotLights  = static_cast<uint32_t>(spotCandidates.size()) - frame.spotCount;
        frame.diagnostics.droppedEnvironmentLights =
            environmentCandidates.empty() ? 0u : static_cast<uint32_t>(environmentCandidates.size() - 1u);

        for (uint32_t i = 0; i < frame.directionalCount; ++i)
        {
            Entity                           entity      = directionalCandidates[i].entity;
            const DirectionalLightComponent& light       = world.getComponent<DirectionalLightComponent>(entity);
            const glm::mat4                  worldMatrix = resolvedLightWorldMatrix(world, entity);

            DirectionalLightFrameData& output = frame.directional[i];
            output                            = {};
            output.directionToLight           = directionToLightFromWorldMatrix(worldMatrix);
            output.intensity                  = sanitizeLightIntensity(light.intensity);
            output.color                      = sanitizeLightColor(light.color);
            output.active                     = light.enabled && light.active;
        }
        if (frame.directionalCount > 0)
        {
            const DirectionalLightComponent& primary =
                world.getComponent<DirectionalLightComponent>(directionalCandidates[0].entity);
            frame.ambientIntensity =
                std::isfinite(primary.ambientIntensity) ? std::max(0.0f, primary.ambientIntensity) : 0.12f;
        }

        const bool shadowsEnabled     = settings.shadowQuality != ShadowQuality::Off;
        frame.shadowResolutionDivisor = settings.shadowQuality == ShadowQuality::Low ? 2 : 1;
        frame.wideShadowFilter        = settings.shadowQuality == ShadowQuality::High;
        uint32_t pointShadowCount     = 0;
        for (uint32_t i = 0; i < frame.pointCount; ++i)
        {
            Entity                     entity      = pointCandidates[i].entity;
            const PointLightComponent& light       = world.getComponent<PointLightComponent>(entity);
            const glm::mat4            worldMatrix = resolvedLightWorldMatrix(world, entity);

            PointLightFrameData& output = frame.point[i];
            output                      = {};
            output.position             = positionFromWorldMatrix(worldMatrix);
            output.range                = sanitizeLightRange(light.range);
            output.falloff              = sanitizeFalloff(light.falloff);
            output.color                = sanitizeLightColor(light.color);
            output.intensity            = sanitizeLightIntensity(light.intensity);

            if (shadowsEnabled && pointShadowCount < MaxPointShadows && light.castsShadows && output.intensity > 0.0f &&
                output.range > ShadowNearPlane)
                frame.shadowPoints[pointShadowCount++] = static_cast<int32_t>(i);
        }
        // Keep the same images when camera motion swaps the distance ranking of two selected lights.
        if (pointShadowCount == 2 &&
            pointCandidates[frame.shadowPoints[0]].entity.id > pointCandidates[frame.shadowPoints[1]].entity.id)
            std::swap(frame.shadowPoints[0], frame.shadowPoints[1]);

        for (uint32_t i = 0; i < frame.spotCount; ++i)
        {
            Entity                    entity      = spotCandidates[i].entity;
            const SpotLightComponent& light       = world.getComponent<SpotLightComponent>(entity);
            const glm::mat4           worldMatrix = resolvedLightWorldMatrix(world, entity);

            float innerAngle = 0.0f;
            float outerAngle = 0.0f;
            sanitizeSpotConeAngles(light.innerConeAngle, light.outerConeAngle, innerAngle, outerAngle);

            SpotLightFrameData& output = frame.spot[i];
            output                     = {};
            output.position            = positionFromWorldMatrix(worldMatrix);
            output.range               = sanitizeLightRange(light.range);
            output.falloff             = sanitizeFalloff(light.falloff);
            output.directionFromLight  = -directionToLightFromWorldMatrix(worldMatrix);
            output.intensity           = sanitizeLightIntensity(light.intensity);
            output.color               = sanitizeLightColor(light.color);
            output.innerConeCos        = std::cos(innerAngle);
            output.outerConeCos        = std::cos(outerAngle);

            if (!shadowsEnabled || frame.shadowSpot >= 0 || !light.castsShadows || output.intensity <= 0.0f ||
                output.range <= ShadowNearPlane || outerAngle >= glm::half_pi<float>())
                continue;

            const auto&     direction  = output.directionFromLight;
            const glm::vec3 up         = std::abs(direction.y) > 0.99f ? glm::vec3{0, 0, 1} : glm::vec3{0, 1, 0};
            const auto      view       = glm::lookAt(output.position, output.position + direction, up);
            auto            projection = glm::perspective(2.0f * outerAngle, 1.0f, ShadowNearPlane, output.range);
            projection[1][1] *= -1.0f;
            frame.shadowSpot           = static_cast<int32_t>(i);
            frame.shadowViewProjection = projection * view;
        }

        if (!environmentCandidates.empty())
        {
            const Entity                     entity      = environmentCandidates.front().entity;
            const EnvironmentLightComponent& environment = world.getComponent<EnvironmentLightComponent>(entity);

            EnvironmentFrameData& output = frame.environment;
            output                       = {};
            output.environmentPath       = environment.environmentPath;
            output.intensity             = sanitizeEnvironmentIntensity(environment.intensity);
            output.rotationRadians       = sanitizeEnvironmentRotation(environment.rotationRadians);
            output.enabled               = environment.enabled && output.intensity > 0.0f;
        }

        return frame;
    }

} // namespace gts::rendering
