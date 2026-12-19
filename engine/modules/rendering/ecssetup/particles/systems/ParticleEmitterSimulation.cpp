#include "ParticleEmitterSystem.h"

#include "IResourceProvider.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <vector>
#include "CameraGpuComponent.h"
#include "ECSWorld.h"
#include "FrustumCuller.h"
#include "GraphicsConstants.h"
#include "ParticleEmitterComponent.h"
#include "ParticleEmitterMath.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleFrameData.h"
#include "RenderCameraSelectionComponent.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

void ParticleEmitterSystem::updateEmitter(const EcsControllerContext&      ctx,
                                          const ParticleEmitterComponent&  emitter,
                                          ParticleEmitterRuntimeComponent& runtime,
                                          const EmitterTransform&          transform,
                                          float                            dt,
                                          const EmitterFramePolicy&        policy)
{
    if (IResourceProvider* resources = gts::rendering::controllerContext(ctx).resources)
    {
        const std::string texturePath =
            emitter.texturePath.empty() ? GraphicsConstants::ENGINE_RESOURCES + "/textures/engine_particle_fallback.png"
                                        : emitter.texturePath;
        if (runtime.textureID == 0 || runtime.boundTexturePath != texturePath)
        {
            runtime.textureID        = resources->requestTexture(texturePath);
            runtime.boundTexturePath = texturePath;
        }
        if (emitter.primitive != ParticlePrimitive::Mesh || emitter.meshPath.empty())
        {
            runtime.meshID = 0;
            runtime.boundMeshPath.clear();
        }
        else if (runtime.meshID == 0 || runtime.boundMeshPath != emitter.meshPath)
        {
            runtime.meshID        = resources->requestMesh(emitter.meshPath);
            runtime.boundMeshPath = emitter.meshPath;
        }
    }
    if (!policy.simulate)
        return;
    if (dt <= 0.0f)
        return;

    const float previousEmitterAge = runtime.emitterAge;
    runtime.emitterAge += dt;

    bool  loopWrapped      = false;
    float previousLocalAge = std::max(0.0f, previousEmitterAge - emitter.startDelay);
    float localAge         = std::max(0.0f, runtime.emitterAge - emitter.startDelay);
    if (emitter.looping && emitter.duration > 0.0f)
    {
        previousLocalAge = std::fmod(previousLocalAge, emitter.duration);
        localAge         = std::fmod(localAge, emitter.duration);
        loopWrapped      = localAge < previousLocalAge;
        if (loopWrapped)
            runtime.burstRepeatCounts.clear();
    }

    const uint32_t maxParticles = std::max(1u, policy.maxParticles);
    if (runtime.particles.capacity() < maxParticles)
        runtime.particles.reserve(maxParticles);
    if (runtime.particles.size() > maxParticles)
        runtime.particles.resize(maxParticles);
    if (runtime.burstRepeatCounts.size() != emitter.bursts.size())
        runtime.burstRepeatCounts.assign(emitter.bursts.size(), 0u);

    for (size_t i = 0; i < runtime.particles.size();)
    {
        ParticleState& particle = runtime.particles[i];
        particle.age += dt;
        if (particle.age >= particle.lifetime)
        {
            const glm::vec3 eventPosition = particle.position;
            runtime.diedThisFrame += 1u;
            removeParticleAt(runtime, i);
            spawnEventParticles(
                emitter, runtime, transform, eventPosition, emitter.collision.spawnOnDeathCount, maxParticles);
            continue;
        }

        applyForces(emitter, transform, particle, dt);
        const float dragFactor = std::max(0.0f, 1.0f - emitter.drag * dt);
        particle.velocity *= dragFactor;
        particle.position += particle.velocity * dt;
        particle.rotation += particle.spin * dt;
        particle.meshRotation += particle.meshSpin * dt;
        glm::vec3  collisionEventPosition = particle.position;
        bool       killedByCollision      = false;
        const bool collided = applyCollision(emitter, runtime, particle, collisionEventPosition, killedByCollision);
        if (killedByCollision)
        {
            removeParticleAt(runtime, i);
            spawnEventParticles(emitter,
                                runtime,
                                transform,
                                collisionEventPosition,
                                emitter.collision.spawnOnCollisionCount,
                                maxParticles);
            continue;
        }
        if (collided && emitter.collision.spawnOnCollisionCount > 0u)
        {
            spawnEventParticles(emitter,
                                runtime,
                                transform,
                                collisionEventPosition,
                                emitter.collision.spawnOnCollisionCount,
                                maxParticles);
        }
        ++i;
    }

    if (!emitter.enabled || emitter.intensity <= 0.0f)
        return;
    if (runtime.emitterAge < emitter.startDelay)
        return;
    if (!emitter.looping && emitter.duration > 0.0f && localAge > emitter.duration)
        return;

    if (emitter.emissionRate > 0.0f)
    {
        runtime.spawnAccumulator += emitter.emissionRate * emitter.intensity * policy.spawnScale * dt;
        uint32_t spawnCount = static_cast<uint32_t>(runtime.spawnAccumulator);
        runtime.spawnAccumulator -= static_cast<float>(spawnCount);
        if (policy.maxSpawnPerFrame != std::numeric_limits<uint32_t>::max() && spawnCount > policy.maxSpawnPerFrame)
        {
            runtime.budgetSkippedSpawnsThisFrame += spawnCount - policy.maxSpawnPerFrame;
            spawnCount               = policy.maxSpawnPerFrame;
            runtime.spawnAccumulator = 0.0f;
        }
        spawnParticles(emitter, runtime, transform, spawnCount, maxParticles);
    }

    spawnBursts(
        emitter, runtime, transform, previousLocalAge, localAge, loopWrapped, maxParticles, policy.maxSpawnPerFrame);
}

void ParticleEmitterSystem::spawnParticles(const ParticleEmitterComponent&  emitter,
                                           ParticleEmitterRuntimeComponent& runtime,
                                           const EmitterTransform&          transform,
                                           uint32_t                         count,
                                           uint32_t                         maxParticles)
{
    const uint32_t available = maxParticles - static_cast<uint32_t>(runtime.particles.size());
    if (count > available)
        runtime.budgetSkippedSpawnsThisFrame += count - available;
    count = std::min(count, available);

    for (uint32_t i = 0; i < count; ++i)
    {
        spawnParticle(emitter, runtime, transform, nullptr);
        runtime.spawnedThisFrame += 1u;
    }
}

void ParticleEmitterSystem::spawnBursts(const ParticleEmitterComponent&  emitter,
                                        ParticleEmitterRuntimeComponent& runtime,
                                        const EmitterTransform&          transform,
                                        float                            previousLocalAge,
                                        float                            localAge,
                                        bool                             loopWrapped,
                                        uint32_t                         maxParticles,
                                        uint32_t                         maxSpawnPerFrame)
{
    for (size_t i = 0; i < emitter.bursts.size(); ++i)
    {
        const ParticleBurst& burst       = emitter.bursts[i];
        uint32_t&            repeatIndex = runtime.burstRepeatCounts[i];
        const uint32_t       maxRepeats  = std::max(1u, burst.repeatCount + 1u);

        while (repeatIndex < maxRepeats)
        {
            const float triggerTime =
                burst.time + static_cast<float>(repeatIndex) * std::max(0.0f, burst.repeatInterval);
            const bool firstBurstWindow = repeatIndex == 0u && previousLocalAge <= 0.0f;
            const bool triggered        = loopWrapped ? (triggerTime > previousLocalAge || triggerTime <= localAge)
                                                      : ((triggerTime > previousLocalAge && triggerTime <= localAge) ||
                                                         (firstBurstWindow && triggerTime <= localAge));
            if (!triggered)
                break;

            const uint32_t count =
                burst.countMax > burst.countMin
                    ? static_cast<uint32_t>(ParticleEmitterMath::randomRange(runtime.rngState,
                                                                             static_cast<float>(burst.countMin),
                                                                             static_cast<float>(burst.countMax + 1u)))
                    : burst.countMin;
            uint32_t burstCount = count;
            if (maxSpawnPerFrame != std::numeric_limits<uint32_t>::max())
            {
                const uint32_t remainingFrameSpawns =
                    runtime.spawnedThisFrame >= maxSpawnPerFrame ? 0u : maxSpawnPerFrame - runtime.spawnedThisFrame;
                if (burstCount > remainingFrameSpawns)
                {
                    runtime.budgetSkippedSpawnsThisFrame += burstCount - remainingFrameSpawns;
                    burstCount = remainingFrameSpawns;
                }
            }
            spawnParticles(emitter, runtime, transform, burstCount, maxParticles);
            repeatIndex += 1;

            if (burst.repeatInterval <= 0.0f)
                break;
        }
    }
}

void ParticleEmitterSystem::applyForces(const ParticleEmitterComponent& emitter,
                                        const EmitterTransform&         transform,
                                        ParticleState&                  particle,
                                        float                           dt)
{
    glm::vec3       acceleration  = emitter.forces.acceleration + emitter.forces.wind;
    const glm::vec3 localPosition = emitter.localSpace
                                        ? particle.position
                                        : glm::vec3(transform.inverseWorldMatrix * glm::vec4(particle.position, 1.0f));
    const glm::vec3 radial        = ParticleEmitterMath::radialDirection(localPosition);

    if (emitter.forces.radial != 0.0f)
        acceleration += radial * emitter.forces.radial;

    if (emitter.forces.vortex != 0.0f)
        acceleration += ParticleEmitterMath::tangentDirection(radial) * emitter.forces.vortex;

    if (emitter.forces.noiseStrength != 0.0f)
    {
        const float scale = std::max(0.0001f, emitter.forces.noiseScale);
        const float n1    = std::sin((localPosition.x + particle.age) * 12.9898f * scale);
        const float n2    = std::sin((localPosition.y + particle.age) * 78.2330f * scale);
        const float n3    = std::sin((localPosition.z + particle.age) * 37.7190f * scale);
        acceleration += glm::normalize(glm::vec3(n1, n2, n3) + glm::vec3(0.001f)) * emitter.forces.noiseStrength;
    }

    particle.velocity += acceleration * dt;
}

void ParticleEmitterSystem::removeParticleAt(ParticleEmitterRuntimeComponent& runtime, size_t index)
{
    if (index + 1u < runtime.particles.size())
        runtime.particles[index] = runtime.particles.back();
    runtime.particles.pop_back();
}

bool ParticleEmitterSystem::applyCollision(const ParticleEmitterComponent&  emitter,
                                           ParticleEmitterRuntimeComponent& runtime,
                                           ParticleState&                   particle,
                                           glm::vec3&                       eventPosition,
                                           bool&                            killed)
{
    if (emitter.collision.mode != ParticleCollisionMode::GroundPlane)
        return false;

    const float groundY   = emitter.collision.groundY;
    const float particleY = particle.position.y;

    if (particleY >= groundY)
        return false;

    eventPosition = particle.position;
    runtime.collisionEventsThisFrame += 1u;

    if (emitter.collision.killOnCollision)
    {
        runtime.diedThisFrame += 1u;
        killed = true;
        return true;
    }

    particle.position.y = groundY;
    particle.velocity.y = std::abs(particle.velocity.y) * std::max(0.0f, emitter.collision.bounce);
    particle.velocity.x *= glm::clamp(emitter.collision.damping, 0.0f, 1.0f);
    particle.velocity.z *= glm::clamp(emitter.collision.damping, 0.0f, 1.0f);
    killed = false;
    return true;
}

void ParticleEmitterSystem::spawnEventParticles(const ParticleEmitterComponent&  emitter,
                                                ParticleEmitterRuntimeComponent& runtime,
                                                const EmitterTransform&          transform,
                                                const glm::vec3&                 position,
                                                uint32_t                         count,
                                                uint32_t                         maxParticles)
{
    if (count == 0u || emitter.collision.maxEventSpawnsPerFrame == 0u)
        return;

    const uint32_t remainingEventBudget = runtime.eventSpawnsThisFrame >= emitter.collision.maxEventSpawnsPerFrame
                                              ? 0u
                                              : emitter.collision.maxEventSpawnsPerFrame - runtime.eventSpawnsThisFrame;
    count                               = std::min(count, remainingEventBudget);

    const uint32_t available =
        maxParticles > runtime.particles.size() ? maxParticles - static_cast<uint32_t>(runtime.particles.size()) : 0u;
    if (count > available)
        runtime.budgetSkippedSpawnsThisFrame += count - available;
    count = std::min(count, available);

    for (uint32_t i = 0; i < count; ++i)
    {
        spawnParticle(emitter, runtime, transform, &position);
        runtime.spawnedThisFrame += 1u;
        runtime.eventSpawnsThisFrame += 1u;
    }
}

void ParticleEmitterSystem::spawnParticle(const ParticleEmitterComponent&  emitter,
                                          ParticleEmitterRuntimeComponent& runtime,
                                          const EmitterTransform&          transform,
                                          const glm::vec3*                 positionOverride)
{
    ParticleState particle;
    const float   minLifetime = std::max(0.01f, std::min(emitter.lifetimeMin, emitter.lifetimeMax));
    const float   maxLifetime = std::max(minLifetime, std::max(emitter.lifetimeMin, emitter.lifetimeMax));
    particle.lifetime         = ParticleEmitterMath::randomRange(runtime.rngState, minLifetime, maxLifetime);

    const glm::vec3 localPosition = ParticleEmitterMath::sampleShape(emitter, runtime.rngState);
    const glm::vec3 radial        = ParticleEmitterMath::radialDirection(localPosition);
    const glm::vec3 tangent       = ParticleEmitterMath::tangentDirection(radial);
    const float     radialSpeed =
        ParticleEmitterMath::randomRange(runtime.rngState, emitter.radialVelocityMin, emitter.radialVelocityMax);

    glm::vec3 velocity = emitter.initialVelocity;
    velocity += ParticleEmitterMath::randomUnitVector(runtime.rngState) * emitter.velocitySpread;
    velocity += radial * radialSpeed;
    velocity += tangent * emitter.tangentVelocity;

    if (emitter.localSpace)
    {
        particle.position = positionOverride == nullptr ? localPosition : *positionOverride;
        particle.velocity = velocity;
    }
    else
    {
        particle.position = positionOverride == nullptr
                                ? glm::vec3(transform.worldMatrix * glm::vec4(localPosition, 1.0f))
                                : *positionOverride;
        particle.velocity = transform.worldLinear * velocity;
    }

    particle.tint = ParticleEmitterMath::applyColorVariation(
        emitter.baseTint, emitter.hueVariation, emitter.valueVariation, runtime.rngState);
    particle.rotation  = ParticleEmitterMath::randomRange(runtime.rngState, 0.0f, ParticleEmitterMath::Pi * 2.0f);
    particle.spin      = ParticleEmitterMath::randomRange(runtime.rngState, emitter.spinMin, emitter.spinMax);
    particle.sizeScale = ParticleEmitterMath::randomRange(
        runtime.rngState, 1.0f - emitter.sizeRandomness, 1.0f + emitter.sizeRandomness);
    const float minAspect = std::max(0.01f, std::min(emitter.aspectRatioMin, emitter.aspectRatioMax));
    const float maxAspect = std::max(minAspect, std::max(emitter.aspectRatioMin, emitter.aspectRatioMax));
    particle.aspectRatio  = ParticleEmitterMath::randomRange(runtime.rngState, minAspect, maxAspect);
    particle.meshRotation =
        emitter.randomMeshRotation
            ? glm::vec3{ParticleEmitterMath::randomRange(runtime.rngState, 0.0f, ParticleEmitterMath::Pi * 2.0f),
                        ParticleEmitterMath::randomRange(runtime.rngState, 0.0f, ParticleEmitterMath::Pi * 2.0f),
                        ParticleEmitterMath::randomRange(runtime.rngState, 0.0f, ParticleEmitterMath::Pi * 2.0f)}
            : glm::vec3{0.0f, 0.0f, 0.0f};
    particle.meshSpin = {ParticleEmitterMath::randomRange(
                             runtime.rngState, emitter.meshAngularVelocityMin.x, emitter.meshAngularVelocityMax.x),
                         ParticleEmitterMath::randomRange(
                             runtime.rngState, emitter.meshAngularVelocityMin.y, emitter.meshAngularVelocityMax.y),
                         ParticleEmitterMath::randomRange(
                             runtime.rngState, emitter.meshAngularVelocityMin.z, emitter.meshAngularVelocityMax.z)};
    particle.frameOffset =
        emitter.flipbook.randomStart
            ? ParticleEmitterMath::randomRange(
                  runtime.rngState, 0.0f, static_cast<float>(std::max(1u, emitter.flipbook.frameCount)))
            : 0.0f;

    runtime.particles.push_back(particle);
}
