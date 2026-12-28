#include "ParticleModuleAuthoring.h"

#include <cstdint>
#include <vector>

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
} // namespace gts::particles
