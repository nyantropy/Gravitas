#include "ParticleModuleAuthoring.h"
#include "GroundPlane.h"
#include "ParticleGraphDiagnostics.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <sstream>
#include <utility>

namespace gts::particles
{
    ParticleModuleInstance moduleFromDescriptor(const ParticleModuleDefinition& definition,
                                                const ParticleEmitterComponent& emitter)
    {
        ParticleModuleInstance module = makeDefaultModuleInstance(definition);

        if (definition.typeId == "spawn.basic")
        {
            setBoolParameter(module, "emitterEnabled", emitter.enabled);
            setFloatParameter(module, "emissionRate", emitter.emissionRate);
            setUIntParameter(module, "maxParticles", emitter.maxParticles);
            setFloatParameter(module, "intensity", emitter.intensity);
            setFloatParameter(module, "effectScale", emitter.runtime.effectScale);
            setFloatParameter(module, "importance", emitter.runtime.importance);
            setUIntParameter(module, "budgetWeight", emitter.runtime.budgetWeight);
            setUIntParameter(module, "maxSpawnPerFrame", emitter.runtime.maxSpawnPerFrame);
        }
        else if (definition.typeId == "lifetime.basic")
        {
            setBoolParameter(module, "looping", emitter.looping);
            setFloatParameter(module, "lifetimeMin", emitter.lifetimeMin);
            setFloatParameter(module, "lifetimeMax", emitter.lifetimeMax);
            setFloatParameter(module, "duration", emitter.duration);
            setFloatParameter(module, "startDelay", emitter.startDelay);
        }
        else if (definition.typeId == "shape.basic")
        {
            setUIntParameter(module, "shape", static_cast<uint32_t>(emitter.shape));
            setFloatParameter(module, "sphereRadius", emitter.sphereRadius);
            setFloatParameter(module, "boxX", emitter.boxExtents.x);
            setFloatParameter(module, "boxY", emitter.boxExtents.y);
            setFloatParameter(module, "boxZ", emitter.boxExtents.z);
            setFloatParameter(module, "discRadius", emitter.discRadius);
            setFloatParameter(module, "ringInnerRadius", emitter.ringInnerRadius);
            setFloatParameter(module, "ringOuterRadius", emitter.ringOuterRadius);
            setFloatParameter(module, "cylinderRadius", emitter.cylinderRadius);
            setFloatParameter(module, "cylinderHeight", emitter.cylinderHeight);
        }
        else if (definition.typeId == "velocity.basic")
        {
            setFloatParameter(module, "initialVelocityX", emitter.initialVelocity.x);
            setFloatParameter(module, "initialVelocityY", emitter.initialVelocity.y);
            setFloatParameter(module, "initialVelocityZ", emitter.initialVelocity.z);
            setFloatParameter(module, "velocitySpread", emitter.velocitySpread);
            setFloatParameter(module, "radialVelocityMin", emitter.radialVelocityMin);
            setFloatParameter(module, "radialVelocityMax", emitter.radialVelocityMax);
            setFloatParameter(module, "tangentVelocity", emitter.tangentVelocity);
            setFloatParameter(module, "drag", emitter.drag);
        }
        else if (definition.typeId == "forces.basic")
        {
            setFloatParameter(module, "accelerationX", emitter.forces.acceleration.x);
            setFloatParameter(module, "accelerationY", emitter.forces.acceleration.y);
            setFloatParameter(module, "accelerationZ", emitter.forces.acceleration.z);
            setFloatParameter(module, "windX", emitter.forces.wind.x);
            setFloatParameter(module, "windY", emitter.forces.wind.y);
            setFloatParameter(module, "windZ", emitter.forces.wind.z);
            setFloatParameter(module, "vortex", emitter.forces.vortex);
            setFloatParameter(module, "radial", emitter.forces.radial);
            setFloatParameter(module, "noiseStrength", emitter.forces.noiseStrength);
            setFloatParameter(module, "noiseScale", emitter.forces.noiseScale);
            setUIntParameter(module, "collisionMode", static_cast<uint32_t>(emitter.collision.mode));
            setFloatParameter(module, "collisionGroundY", emitter.collision.groundY);
            setFloatParameter(module, "collisionBounce", emitter.collision.bounce);
            setFloatParameter(module, "collisionDamping", emitter.collision.damping);
            setBoolParameter(module, "killOnCollision", emitter.collision.killOnCollision);
            setUIntParameter(module, "spawnOnDeathCount", emitter.collision.spawnOnDeathCount);
            setUIntParameter(module, "spawnOnCollisionCount", emitter.collision.spawnOnCollisionCount);
            setUIntParameter(module, "maxEventSpawnsPerFrame", emitter.collision.maxEventSpawnsPerFrame);
        }
        else if (definition.typeId == "color.basic")
        {
            setFloatParameter(module, "baseTintR", emitter.baseTint.r);
            setFloatParameter(module, "baseTintG", emitter.baseTint.g);
            setFloatParameter(module, "baseTintB", emitter.baseTint.b);
            setFloatParameter(module, "baseTintA", emitter.baseTint.a);
            setColorGradientParameter(module, "colorOverLifetime", emitter.colorOverLifetime);
            setFloatCurveParameter(module, "alphaOverLifetime", emitter.alphaOverLifetime);
            setFloatParameter(module, "hueVariation", emitter.hueVariation);
            setFloatParameter(module, "valueVariation", emitter.valueVariation);
        }
        else if (definition.typeId == "size.basic")
        {
            setFloatCurveParameter(module, "sizeOverLifetime", emitter.sizeOverLifetime);
            setFloatParameter(module, "sizeRandomness", emitter.sizeRandomness);
            setFloatParameter(module, "aspectRatioMin", emitter.aspectRatioMin);
            setFloatParameter(module, "aspectRatioMax", emitter.aspectRatioMax);
        }
        else if (definition.typeId == "rotation.basic")
        {
            setFloatParameter(module, "spinMin", emitter.spinMin);
            setFloatParameter(module, "spinMax", emitter.spinMax);
            setFloatParameter(module, "meshSpinXMin", emitter.meshAngularVelocityMin.x);
            setFloatParameter(module, "meshSpinYMin", emitter.meshAngularVelocityMin.y);
            setFloatParameter(module, "meshSpinZMin", emitter.meshAngularVelocityMin.z);
            setFloatParameter(module, "meshSpinXMax", emitter.meshAngularVelocityMax.x);
            setFloatParameter(module, "meshSpinYMax", emitter.meshAngularVelocityMax.y);
            setFloatParameter(module, "meshSpinZMax", emitter.meshAngularVelocityMax.z);
            setBoolParameter(module, "randomMeshRotation", emitter.randomMeshRotation);
        }
        else if (definition.typeId == "renderer.basic")
        {
            setUIntParameter(module, "primitive", static_cast<uint32_t>(emitter.primitive));
            setUIntParameter(module, "blend", static_cast<uint32_t>(emitter.blend));
            setUIntParameter(module, "spriteShape", static_cast<uint32_t>(emitter.spriteShape));
            setStringParameter(module, "texturePath", emitter.texturePath);
            setStringParameter(module, "meshPath", emitter.meshPath);
            setStringParameter(module, "materialPath", emitter.materialPath);
            setFloatParameter(module, "spriteEdgeSoftness", emitter.spriteEdgeSoftness);
            setFloatParameter(module, "softness", emitter.softness);
            setFloatParameter(module, "meshSoftness", emitter.runtime.meshSoftness);
            setFloatParameter(module, "lightingInfluence", emitter.runtime.lightingInfluence);
            setBoolParameter(module, "frustumCulling", emitter.runtime.frustumCulling);
            setBoolParameter(module, "distanceCulling", emitter.runtime.distanceCulling);
            setBoolParameter(module, "simulateWhenCulled", emitter.runtime.simulateWhenCulled);
            setFloatParameter(module, "cullPadding", emitter.runtime.cullPadding);
            setFloatParameter(module, "maxDrawDistance", emitter.runtime.maxDrawDistance);
            setFloatParameter(module, "lodNearDistance", emitter.runtime.lodNearDistance);
            setFloatParameter(module, "lodFarDistance", emitter.runtime.lodFarDistance);
            setFloatParameter(module, "lodMinSpawnScale", emitter.runtime.lodMinSpawnScale);
            setFloatParameter(module, "lodMinRenderScale", emitter.runtime.lodMinRenderScale);
            setFloatParameter(module, "velocityStretch", emitter.runtime.velocityStretch);
            setFloatParameter(module, "velocityStretchMax", emitter.runtime.velocityStretchMax);
            setFloatParameter(module, "meshScaleX", emitter.meshScale.x);
            setFloatParameter(module, "meshScaleY", emitter.meshScale.y);
            setFloatParameter(module, "meshScaleZ", emitter.meshScale.z);
        }
        else if (definition.typeId == "bursts.basic")
        {
            setBurstTimelineParameter(module, "bursts", emitter.bursts);
        }

        return module;
    }

    std::vector<ParticleModuleInstance> buildModulesFromEmitterDescriptor(const ParticleEmitterComponent& emitter)
    {
        std::vector<ParticleModuleInstance> modules;
        const auto&                         definitions = particleModuleDefinitions();
        modules.reserve(definitions.size());
        for (const ParticleModuleDefinition& definition : definitions)
            modules.push_back(moduleFromDescriptor(definition, emitter));
        return modules;
    }

    void applyParticleModulesToEmitterDescriptor(const std::vector<ParticleModuleInstance>& modules,
                                                 ParticleEmitterComponent&                  emitter)
    {
        const std::vector<const ParticleModuleInstance*> executionPlan = buildParticleModuleExecutionPlan(modules);
        for (const ParticleModuleInstance* inputModule : executionPlan)
        {
            if (inputModule == nullptr)
                continue;

            const ParticleModuleDefinition* definition = findParticleModuleDefinition(inputModule->typeId);
            const ParticleModuleInstance    module =
                definition != nullptr && !inputModule->enabled ? makeDefaultModuleInstance(*definition) : *inputModule;
            if (module.typeId == "spawn.basic")
            {
                emitter.enabled      = boolParameter(module, "emitterEnabled", emitter.enabled);
                emitter.emissionRate = std::max(0.0f, floatParameter(module, "emissionRate", emitter.emissionRate));
                emitter.maxParticles = std::max(1u, uintParameter(module, "maxParticles", emitter.maxParticles));
                emitter.intensity    = std::max(0.0f, floatParameter(module, "intensity", emitter.intensity));
                emitter.runtime.effectScale =
                    std::max(0.0f, floatParameter(module, "effectScale", emitter.runtime.effectScale));
                emitter.runtime.importance =
                    std::max(0.0f, floatParameter(module, "importance", emitter.runtime.importance));
                emitter.runtime.budgetWeight =
                    std::max(1u, uintParameter(module, "budgetWeight", emitter.runtime.budgetWeight));
                emitter.runtime.maxSpawnPerFrame =
                    uintParameter(module, "maxSpawnPerFrame", emitter.runtime.maxSpawnPerFrame);
            }
            else if (module.typeId == "lifetime.basic")
            {
                emitter.looping     = boolParameter(module, "looping", emitter.looping);
                emitter.lifetimeMin = std::max(0.01f, floatParameter(module, "lifetimeMin", emitter.lifetimeMin));
                emitter.lifetimeMax =
                    std::max(emitter.lifetimeMin, floatParameter(module, "lifetimeMax", emitter.lifetimeMax));
                emitter.duration   = std::max(0.0f, floatParameter(module, "duration", emitter.duration));
                emitter.startDelay = std::max(0.0f, floatParameter(module, "startDelay", emitter.startDelay));
            }
            else if (module.typeId == "shape.basic")
            {
                emitter.shape = static_cast<ParticleEmitterShape>(
                    std::min<uint32_t>(uintParameter(module, "shape", static_cast<uint32_t>(emitter.shape)),
                                       static_cast<uint32_t>(ParticleEmitterShape::Ring)));
                emitter.sphereRadius = std::max(0.001f, floatParameter(module, "sphereRadius", emitter.sphereRadius));
                emitter.boxExtents   = {
                    std::max(0.001f, floatParameter(module, "boxX", emitter.boxExtents.x)),
                    std::max(0.001f, floatParameter(module, "boxY", emitter.boxExtents.y)),
                    std::max(0.001f, floatParameter(module, "boxZ", emitter.boxExtents.z)),
                };
                emitter.discRadius = std::max(0.001f, floatParameter(module, "discRadius", emitter.discRadius));
                emitter.ringInnerRadius =
                    std::max(0.0f, floatParameter(module, "ringInnerRadius", emitter.ringInnerRadius));
                emitter.ringOuterRadius = std::max(emitter.ringInnerRadius,
                                                   floatParameter(module, "ringOuterRadius", emitter.ringOuterRadius));
                emitter.cylinderRadius =
                    std::max(0.001f, floatParameter(module, "cylinderRadius", emitter.cylinderRadius));
                emitter.cylinderHeight =
                    std::max(0.001f, floatParameter(module, "cylinderHeight", emitter.cylinderHeight));
            }
            else if (module.typeId == "velocity.basic")
            {
                emitter.initialVelocity = {floatParameter(module, "initialVelocityX", emitter.initialVelocity.x),
                                           floatParameter(module, "initialVelocityY", emitter.initialVelocity.y),
                                           floatParameter(module, "initialVelocityZ", emitter.initialVelocity.z)};
                emitter.velocitySpread =
                    std::max(0.0f, floatParameter(module, "velocitySpread", emitter.velocitySpread));
                emitter.radialVelocityMin = floatParameter(module, "radialVelocityMin", emitter.radialVelocityMin);
                emitter.radialVelocityMax = std::max(
                    emitter.radialVelocityMin, floatParameter(module, "radialVelocityMax", emitter.radialVelocityMax));
                emitter.tangentVelocity = floatParameter(module, "tangentVelocity", emitter.tangentVelocity);
                emitter.drag            = std::max(0.0f, floatParameter(module, "drag", emitter.drag));
            }
            else if (module.typeId == "forces.basic")
            {
                emitter.forces.acceleration = {floatParameter(module, "accelerationX", emitter.forces.acceleration.x),
                                               floatParameter(module, "accelerationY", emitter.forces.acceleration.y),
                                               floatParameter(module, "accelerationZ", emitter.forces.acceleration.z)};
                emitter.forces.wind         = {floatParameter(module, "windX", emitter.forces.wind.x),
                                               floatParameter(module, "windY", emitter.forces.wind.y),
                                               floatParameter(module, "windZ", emitter.forces.wind.z)};
                emitter.forces.vortex       = floatParameter(module, "vortex", emitter.forces.vortex);
                emitter.forces.radial       = floatParameter(module, "radial", emitter.forces.radial);
                emitter.forces.noiseStrength =
                    std::max(0.0f, floatParameter(module, "noiseStrength", emitter.forces.noiseStrength));
                emitter.forces.noiseScale =
                    std::max(0.001f, floatParameter(module, "noiseScale", emitter.forces.noiseScale));
                emitter.collision.mode = static_cast<ParticleCollisionMode>(std::min<uint32_t>(
                    uintParameter(module, "collisionMode", static_cast<uint32_t>(emitter.collision.mode)),
                    static_cast<uint32_t>(ParticleCollisionMode::GroundPlane)));
                const physics::GroundPlane ground{
                    floatParameter(module, "collisionGroundY", emitter.collision.groundY),
                    floatParameter(module, "collisionBounce", emitter.collision.bounce),
                    floatParameter(module, "collisionDamping", emitter.collision.damping)};
                emitter.collision.groundY = ground.height;
                emitter.collision.bounce  = ground.bounce;
                emitter.collision.damping = ground.damping;
                emitter.collision.killOnCollision =
                    boolParameter(module, "killOnCollision", emitter.collision.killOnCollision);
                emitter.collision.spawnOnDeathCount =
                    uintParameter(module, "spawnOnDeathCount", emitter.collision.spawnOnDeathCount);
                emitter.collision.spawnOnCollisionCount =
                    uintParameter(module, "spawnOnCollisionCount", emitter.collision.spawnOnCollisionCount);
                emitter.collision.maxEventSpawnsPerFrame =
                    uintParameter(module, "maxEventSpawnsPerFrame", emitter.collision.maxEventSpawnsPerFrame);
            }
            else if (module.typeId == "color.basic")
            {
                emitter.baseTint = {std::clamp(floatParameter(module, "baseTintR", emitter.baseTint.r), 0.0f, 1.0f),
                                    std::clamp(floatParameter(module, "baseTintG", emitter.baseTint.g), 0.0f, 1.0f),
                                    std::clamp(floatParameter(module, "baseTintB", emitter.baseTint.b), 0.0f, 1.0f),
                                    std::clamp(floatParameter(module, "baseTintA", emitter.baseTint.a), 0.0f, 1.0f)};
                ParticleColorCurve colorCurve =
                    colorGradientParameter(module, "colorOverLifetime", emitter.colorOverLifetime);
                if (colorCurve.empty())
                    colorCurve = {{0.0f, emitter.baseTint}, {1.0f, emitter.baseTint}};
                std::sort(colorCurve.begin(),
                          colorCurve.end(),
                          [](const ParticleColorKey& lhs, const ParticleColorKey& rhs)
                          {
                              return lhs.t < rhs.t;
                          });
                emitter.colorOverLifetime = std::move(colorCurve);

                emitter.hueVariation = std::max(0.0f, floatParameter(module, "hueVariation", emitter.hueVariation));
                emitter.valueVariation =
                    std::max(0.0f, floatParameter(module, "valueVariation", emitter.valueVariation));

                ParticleFloatCurve alphaCurve =
                    floatCurveParameter(module, "alphaOverLifetime", emitter.alphaOverLifetime);
                if (alphaCurve.empty())
                    alphaCurve = {{0.0f, 0.0f}, {0.2f, 1.0f}, {0.8f, 1.0f}, {1.0f, 0.0f}};
                for (ParticleFloatKey& key : alphaCurve)
                    key.value = std::clamp(key.value, 0.0f, 1.0f);
                std::sort(alphaCurve.begin(),
                          alphaCurve.end(),
                          [](const ParticleFloatKey& lhs, const ParticleFloatKey& rhs)
                          {
                              return lhs.t < rhs.t;
                          });
                emitter.alphaOverLifetime = std::move(alphaCurve);
            }
            else if (module.typeId == "size.basic")
            {
                ParticleFloatCurve sizeCurve =
                    floatCurveParameter(module, "sizeOverLifetime", emitter.sizeOverLifetime);
                if (sizeCurve.empty())
                    sizeCurve = {{0.0f, 0.35f}, {1.0f, 0.75f}};
                for (ParticleFloatKey& key : sizeCurve)
                    key.value = std::max(0.001f, key.value);
                std::sort(sizeCurve.begin(),
                          sizeCurve.end(),
                          [](const ParticleFloatKey& lhs, const ParticleFloatKey& rhs)
                          {
                              return lhs.t < rhs.t;
                          });
                emitter.sizeOverLifetime = std::move(sizeCurve);
                emitter.sizeRandomness =
                    std::max(0.0f, floatParameter(module, "sizeRandomness", emitter.sizeRandomness));
                emitter.aspectRatioMin =
                    std::max(0.01f, floatParameter(module, "aspectRatioMin", emitter.aspectRatioMin));
                emitter.aspectRatioMax =
                    std::max(emitter.aspectRatioMin, floatParameter(module, "aspectRatioMax", emitter.aspectRatioMax));
            }
            else if (module.typeId == "rotation.basic")
            {
                emitter.spinMin                = floatParameter(module, "spinMin", emitter.spinMin);
                emitter.spinMax                = floatParameter(module, "spinMax", emitter.spinMax);
                emitter.meshAngularVelocityMin = {
                    floatParameter(module, "meshSpinXMin", emitter.meshAngularVelocityMin.x),
                    floatParameter(module, "meshSpinYMin", emitter.meshAngularVelocityMin.y),
                    floatParameter(module, "meshSpinZMin", emitter.meshAngularVelocityMin.z)};
                emitter.meshAngularVelocityMax = {
                    floatParameter(module, "meshSpinXMax", emitter.meshAngularVelocityMax.x),
                    floatParameter(module, "meshSpinYMax", emitter.meshAngularVelocityMax.y),
                    floatParameter(module, "meshSpinZMax", emitter.meshAngularVelocityMax.z)};
                emitter.randomMeshRotation = boolParameter(module, "randomMeshRotation", emitter.randomMeshRotation);
            }
            else if (module.typeId == "renderer.basic")
            {
                emitter.primitive = static_cast<ParticlePrimitive>(
                    std::min<uint32_t>(uintParameter(module, "primitive", static_cast<uint32_t>(emitter.primitive)),
                                       static_cast<uint32_t>(ParticlePrimitive::Mesh)));
                emitter.blend = static_cast<ParticleBlendMode>(
                    std::min<uint32_t>(uintParameter(module, "blend", static_cast<uint32_t>(emitter.blend)),
                                       static_cast<uint32_t>(ParticleBlendMode::Additive)));
                emitter.spriteShape = static_cast<ParticleSpriteShape>(
                    std::min<uint32_t>(uintParameter(module, "spriteShape", static_cast<uint32_t>(emitter.spriteShape)),
                                       static_cast<uint32_t>(ParticleSpriteShape::Streak)));
                emitter.texturePath  = stringParameter(module, "texturePath", emitter.texturePath);
                emitter.meshPath     = stringParameter(module, "meshPath", emitter.meshPath);
                emitter.materialPath = stringParameter(module, "materialPath", emitter.materialPath);
                emitter.spriteEdgeSoftness =
                    std::max(0.0f, floatParameter(module, "spriteEdgeSoftness", emitter.spriteEdgeSoftness));
                emitter.softness = std::max(0.0f, floatParameter(module, "softness", emitter.softness));
                emitter.runtime.meshSoftness =
                    std::max(0.0f, floatParameter(module, "meshSoftness", emitter.runtime.meshSoftness));
                emitter.runtime.lightingInfluence = glm::clamp(
                    floatParameter(module, "lightingInfluence", emitter.runtime.lightingInfluence), 0.0f, 1.0f);
                emitter.runtime.frustumCulling =
                    boolParameter(module, "frustumCulling", emitter.runtime.frustumCulling);
                emitter.runtime.distanceCulling =
                    boolParameter(module, "distanceCulling", emitter.runtime.distanceCulling);
                emitter.runtime.simulateWhenCulled =
                    boolParameter(module, "simulateWhenCulled", emitter.runtime.simulateWhenCulled);
                emitter.runtime.cullPadding =
                    std::max(0.0f, floatParameter(module, "cullPadding", emitter.runtime.cullPadding));
                emitter.runtime.maxDrawDistance =
                    std::max(0.0f, floatParameter(module, "maxDrawDistance", emitter.runtime.maxDrawDistance));
                emitter.runtime.lodNearDistance =
                    std::max(0.0f, floatParameter(module, "lodNearDistance", emitter.runtime.lodNearDistance));
                emitter.runtime.lodFarDistance =
                    std::max(emitter.runtime.lodNearDistance,
                             floatParameter(module, "lodFarDistance", emitter.runtime.lodFarDistance));
                emitter.runtime.lodMinSpawnScale = glm::clamp(
                    floatParameter(module, "lodMinSpawnScale", emitter.runtime.lodMinSpawnScale), 0.0f, 1.0f);
                emitter.runtime.lodMinRenderScale = glm::clamp(
                    floatParameter(module, "lodMinRenderScale", emitter.runtime.lodMinRenderScale), 0.0f, 1.0f);
                emitter.runtime.velocityStretch =
                    std::max(0.0f, floatParameter(module, "velocityStretch", emitter.runtime.velocityStretch));
                emitter.runtime.velocityStretchMax =
                    std::max(0.0f, floatParameter(module, "velocityStretchMax", emitter.runtime.velocityStretchMax));
                emitter.meshScale = {std::max(0.001f, floatParameter(module, "meshScaleX", emitter.meshScale.x)),
                                     std::max(0.001f, floatParameter(module, "meshScaleY", emitter.meshScale.y)),
                                     std::max(0.001f, floatParameter(module, "meshScaleZ", emitter.meshScale.z))};
            }
            else if (module.typeId == "bursts.basic")
            {
                std::vector<ParticleBurst> bursts = burstTimelineParameter(module, "bursts", emitter.bursts);
                for (ParticleBurst& burst : bursts)
                {
                    burst.time           = std::max(0.0f, burst.time);
                    burst.countMax       = std::max(burst.countMin, burst.countMax);
                    burst.repeatInterval = std::max(0.0f, burst.repeatInterval);
                }
                std::sort(bursts.begin(),
                          bursts.end(),
                          [](const ParticleBurst& lhs, const ParticleBurst& rhs)
                          {
                              return lhs.time < rhs.time;
                          });
                emitter.bursts = std::move(bursts);
            }
        }
    }

    void migrateParticleEmitterModules(std::vector<ParticleModuleInstance>& modules,
                                       ParticleEmitterComponent&            descriptor)
    {
        if (modules.empty())
        {
            modules = buildModulesFromEmitterDescriptor(descriptor);
            return;
        }

        for (ParticleModuleInstance& module : modules)
            completeModuleParameters(module);

        for (const ParticleModuleDefinition& definition : particleModuleDefinitions())
        {
            const auto it = std::find_if(modules.begin(),
                                         modules.end(),
                                         [&](const ParticleModuleInstance& module)
                                         {
                                             return module.typeId == definition.typeId;
                                         });
            if (it == modules.end())
                modules.push_back(moduleFromDescriptor(definition, descriptor));
        }

        applyParticleModulesToEmitterDescriptor(modules, descriptor);
    }
} // namespace gts::particles
