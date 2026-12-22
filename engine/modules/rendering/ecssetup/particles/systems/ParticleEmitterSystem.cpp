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
#include "ParticleEffectRuntimeComponent.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleFrameData.h"
#include "RenderCameraSelectionComponent.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

void ParticleEmitterSystem::setDetailedMetricsEnabled(bool enabled)
{
    detailedMetricsEnabled = enabled;
}

ParticleEmitterSystem::Metrics ParticleEmitterSystem::getLastMetrics()
{
    return lastMetricsStorage();
}

void ParticleEmitterSystem::update(const EcsControllerContext& ctx)
{
    using Clock = std::chrono::steady_clock;

    Metrics    metrics;
    const bool detailed    = detailedMetricsEnabled;
    const auto updateStart = detailed ? Clock::now() : Clock::time_point{};
    auto       stageStart  = updateStart;

    ParticleFrameDataComponent& frameComponent  = ctx.world.hasAny<ParticleFrameDataComponent>()
                                                      ? ctx.world.getSingleton<ParticleFrameDataComponent>()
                                                      : ctx.world.createSingleton<ParticleFrameDataComponent>();
    ParticleBudgetComponent&    budgetComponent = ctx.world.hasAny<ParticleBudgetComponent>()
                                                      ? ctx.world.getSingleton<ParticleBudgetComponent>()
                                                      : ctx.world.createSingleton<ParticleBudgetComponent>();
    ParticleBudgetState&        budget          = budgetComponent.state;
    budget.resetFrameStats();

    ParticleFrameData& frameData = frameComponent.frameData;
    frameData.clear();

    {
        auto& commands = ctx.world.commands();
        ctx.world.forEachSnapshot<ParticleEmitterRuntimeComponent>(
            [&](Entity entity, ParticleEmitterRuntimeComponent&)
            {
                if (!ctx.world.hasComponent<ParticleEmitterComponent>(entity))
                    commands.removeComponent<ParticleEmitterRuntimeComponent>(entity);
            });
    }
    {
        auto& commands = ctx.world.commands();
        ctx.world.forEachSnapshot<ParticleEmitterComponent>(
            [&](Entity entity, const ParticleEmitterComponent& emitter)
            {
                if (ctx.world.hasComponent<ParticleEmitterRuntimeComponent>(entity))
                    return;

                ParticleEmitterRuntimeComponent runtime;
                runtime.rngState = emitter.randomSeed == 0u ? entity.id + 1u : emitter.randomSeed;
                runtime.particles.reserve(emitter.maxParticles);
                commands.addComponent<ParticleEmitterRuntimeComponent>(entity, runtime);
            });
    }
    if (detailed)
    {
        const auto now                  = Clock::now();
        metrics.runtimeMaintenanceCpuMs = elapsedMs(stageStart, now);
        stageStart                      = now;
    }

    float dt = 1.0f / 60.0f;
    if (ctx.time != nullptr)
    {
        const float frameDelta = ctx.time->unscaledDeltaTime > 0.0f ? ctx.time->unscaledDeltaTime : ctx.time->deltaTime;
        dt                     = glm::clamp(frameDelta, 0.0f, 0.1f);
    }
    const CameraInfo camera = resolveActiveCamera(ctx.world);

    BudgetFrame budgetFrame;
    budgetFrame.maxSimulatedParticles = budget.maxSimulatedParticles;
    budgetFrame.maxSpawnedPerFrame    = budget.maxSpawnedPerFrame;

    const auto countBudget = [&](const ParticleEmitterComponent& emitter)
    {
        budgetFrame.totalWeight += emitterBudgetWeight(emitter);
        budget.requestedSimulatedParticles += emitter.maxParticles;
    };
    ctx.world.forEach<ParticleEmitterComponent>(
        [&](Entity, const ParticleEmitterComponent& emitter)
        {
            countBudget(emitter);
        });
    ctx.world.forEach<ParticleEffectRuntimeComponent>(
        [&](Entity, const ParticleEffectRuntimeComponent& effect)
        {
            for (const auto& layer : effect.layers)
                countBudget(layer.descriptor);
        });

    frameData.cameraViewID = camera.viewID;
    frameData.renderBudget = budget.maxRenderedParticles;
    if (detailed)
    {
        const auto now     = Clock::now();
        metrics.setupCpuMs = elapsedMs(stageStart, now);
        stageStart         = now;
    }

    alphaParticles.clear();
    additiveParticles.clear();
    alphaMeshParticles.clear();
    additiveMeshParticles.clear();

    const auto simulationTransform = [](const WorldTransformComponent& worldTransform)
    {
        EmitterTransform emitterTransform;
        emitterTransform.worldMatrix        = worldTransform.matrix;
        emitterTransform.inverseWorldMatrix = glm::inverse(worldTransform.matrix);
        emitterTransform.worldLinear        = glm::mat3(worldTransform.matrix);
        emitterTransform.origin             = gts::transform::worldPositionFromMatrix(worldTransform.matrix);
        return emitterTransform;
    };

    const auto simulate = [&](const ParticleEmitterComponent&  emitter,
                              ParticleEmitterRuntimeComponent& runtime,
                              const EmitterTransform&          emitterTransform)
    {
        frameData.emitterCount += 1;

        runtime.spawnedThisFrame             = 0;
        runtime.diedThisFrame                = 0;
        runtime.collisionEventsThisFrame     = 0;
        runtime.eventSpawnsThisFrame         = 0;
        runtime.budgetSkippedSpawnsThisFrame = 0;
        runtime.cullReason                   = ParticleCullReason::None;

        EmitterFramePolicy policy;
        const auto         policyStart = detailed ? Clock::now() : Clock::time_point{};

        applyVisibilityPolicy(emitter, runtime, emitterTransform, camera);

        policy.maxParticles = budgetShare(
            budgetFrame.maxSimulatedParticles, budgetFrame.totalWeight, emitter, std::max(1u, emitter.maxParticles));
        runtime.budgetedMaxParticles = policy.maxParticles;

        const uint32_t localSpawnBudget = emitter.runtime.maxSpawnPerFrame == 0u ? std::numeric_limits<uint32_t>::max()
                                                                                 : emitter.runtime.maxSpawnPerFrame;
        const uint32_t globalSpawnShare =
            budgetShare(budgetFrame.maxSpawnedPerFrame, budgetFrame.totalWeight, emitter, localSpawnBudget);
        policy.maxSpawnPerFrame = std::min(localSpawnBudget, globalSpawnShare);
        runtime.budgetedSpawnPerFrame =
            policy.maxSpawnPerFrame == std::numeric_limits<uint32_t>::max() ? 0u : policy.maxSpawnPerFrame;

        const float scale = std::max(0.0f, emitter.runtime.effectScale);
        policy.spawnScale = scale * runtime.lodSpawnScale;
        policy.simulate   = runtime.visible || emitter.runtime.simulateWhenCulled;

        if (detailed)
            metrics.policyCpuMs += elapsedMs(policyStart, Clock::now());

        const float emitterDt       = runtime.playbackPaused ? 0.0f : dt * std::max(0.0f, runtime.playbackTimeScale);
        const auto  simulationStart = detailed ? Clock::now() : Clock::time_point{};

        updateEmitter(ctx, emitter, runtime, emitterTransform, emitterDt, policy);
        if (detailed)
            metrics.simulationCpuMs += elapsedMs(simulationStart, Clock::now());

        const auto boundsStart = detailed ? Clock::now() : Clock::time_point{};

        refreshRuntimeBounds(emitter, runtime, emitterTransform);
        applyVisibilityPolicy(emitter, runtime, emitterTransform, camera);
        if (detailed)
            metrics.boundsVisibilityCpuMs += elapsedMs(boundsStart, Clock::now());

        frameData.simulatedParticleCount += static_cast<uint32_t>(runtime.particles.size());
        frameData.collisionEventCount += runtime.collisionEventsThisFrame;
        frameData.deathEventCount += runtime.diedThisFrame;
        frameData.eventSpawnedParticleCount += runtime.eventSpawnsThisFrame;
        budget.activeParticles += static_cast<uint32_t>(runtime.particles.size());
        budget.spawnedParticles += runtime.spawnedThisFrame;
        budget.collisionEvents += runtime.collisionEventsThisFrame;
        budget.deathEvents += runtime.diedThisFrame;
        budget.eventSpawnedParticles += runtime.eventSpawnsThisFrame;
        if (runtime.budgetSkippedSpawnsThisFrame > 0u)
            budget.budgetClippedEmitters += 1u;

        if (camera.viewID == 0 || runtime.textureID == 0)
            return;
        if (!runtime.visible)
        {
            frameData.culledEmitterCount += 1;
            budget.culledEmitters += 1u;
            return;
        }

        frameData.visibleEmitterCount += 1;
        const auto extractionStart = detailed ? Clock::now() : Clock::time_point{};

        extractEmitter(emitter, runtime, emitterTransform, camera);
        if (detailed)
            metrics.extractionCpuMs += elapsedMs(extractionStart, Clock::now());
    };
    ctx.world.forEach<ParticleEmitterComponent, ParticleEmitterRuntimeComponent, WorldTransformComponent>(
        [&](Entity,
            const ParticleEmitterComponent&  emitter,
            ParticleEmitterRuntimeComponent& runtime,
            const WorldTransformComponent&   transform)
        {
            simulate(emitter, runtime, simulationTransform(transform));
        });
    ctx.world.forEach<ParticleEffectRuntimeComponent, WorldTransformComponent>(
        [&](Entity, ParticleEffectRuntimeComponent& effect, const WorldTransformComponent& transform)
        {
            const auto emitterTransform = simulationTransform(transform);
            for (auto& layer : effect.layers)
                simulate(layer.descriptor, layer.runtime, emitterTransform);
        });

    if (detailed)
        stageStart = Clock::now();
    buildFrameData(frameData, budget);
    if (detailed)
    {
        const auto now          = Clock::now();
        metrics.frameBuildCpuMs = elapsedMs(stageStart, now);
        metrics.totalCpuMs      = elapsedMs(updateStart, now);
    }

    metrics.emitterCount               = frameData.emitterCount;
    metrics.visibleEmitterCount        = frameData.visibleEmitterCount;
    metrics.culledEmitterCount         = frameData.culledEmitterCount;
    metrics.simulatedParticleCount     = frameData.simulatedParticleCount;
    metrics.renderedParticleCount      = frameData.renderedParticleCount;
    metrics.budgetClippedParticleCount = frameData.budgetClippedParticleCount;
    lastMetricsStorage()               = metrics;
}

float ParticleEmitterSystem::elapsedMs(std::chrono::steady_clock::time_point start,
                                       std::chrono::steady_clock::time_point end)
{
    return std::chrono::duration<float, std::milli>(end - start).count();
}

ParticleEmitterSystem::Metrics& ParticleEmitterSystem::lastMetricsStorage()
{
    static Metrics metrics;
    return metrics;
}

ParticleEmitterSystem::CameraInfo ParticleEmitterSystem::resolveActiveCamera(ECSWorld& world)
{
    CameraInfo info;
    const auto useCamera = [&](CameraGpuComponent& camera)
    {
        if (!camera.active || camera.viewID == 0)
            return false;

        info.viewID                 = camera.viewID;
        info.viewMatrix             = camera.viewMatrix;
        info.projMatrix             = camera.projMatrix;
        info.frustum                = FrustumCuller::extractPlanesFromMatrix(camera.projMatrix * camera.viewMatrix);
        const glm::mat4 inverseView = glm::inverse(camera.viewMatrix);
        info.position               = glm::vec3(inverseView[3]);
        return true;
    };

    if (world.hasAny<RenderCameraSelectionComponent>())
    {
        const Entity preferred = world.getSingleton<RenderCameraSelectionComponent>().preferredCamera;
        if (preferred.id != std::numeric_limits<EntityId>::max() && world.hasComponent<CameraGpuComponent>(preferred))
        {
            CameraGpuComponent& camera = world.getComponent<CameraGpuComponent>(preferred);
            useCamera(camera);
        }
    }

    world.forEach<CameraGpuComponent>(
        [&](Entity, CameraGpuComponent& camera)
        {
            if (info.viewID != 0)
                return;

            useCamera(camera);
        });
    return info;
}

float ParticleEmitterSystem::emitterBudgetWeight(const ParticleEmitterComponent& emitter)
{
    const float importance = std::max(0.01f, emitter.runtime.importance);
    const float weight     = static_cast<float>(std::max(1u, emitter.runtime.budgetWeight));
    return importance * weight * static_cast<float>(std::max(1u, emitter.maxParticles));
}

uint32_t ParticleEmitterSystem::budgetShare(uint32_t                        globalBudget,
                                            float                           totalWeight,
                                            const ParticleEmitterComponent& emitter,
                                            uint32_t                        requested)
{
    if (globalBudget == 0u)
        return requested;
    if (totalWeight <= 0.0f)
        return std::min(requested, globalBudget);

    const float share = static_cast<float>(globalBudget) * emitterBudgetWeight(emitter) / totalWeight;
    return std::min(requested, std::max(1u, static_cast<uint32_t>(std::floor(share))));
}

float ParticleEmitterSystem::distanceLodScale(float distance, float nearDistance, float farDistance, float minScale)
{
    const float nearValue = std::max(0.0f, nearDistance);
    const float farValue  = std::max(nearValue + 0.001f, farDistance);
    const float t         = glm::clamp((distance - nearValue) / (farValue - nearValue), 0.0f, 1.0f);
    return glm::mix(1.0f, glm::clamp(minScale, 0.0f, 1.0f), t);
}

void ParticleEmitterSystem::refreshRuntimeBounds(const ParticleEmitterComponent&  emitter,
                                                 ParticleEmitterRuntimeComponent& runtime,
                                                 const EmitterTransform&          transform)
{
    if (runtime.particles.empty())
    {
        runtime.hasBounds    = false;
        runtime.boundsMin    = transform.origin;
        runtime.boundsMax    = runtime.boundsMin;
        runtime.boundsCenter = runtime.boundsMin;
        runtime.boundsRadius = 0.0f;
        return;
    }

    const glm::mat4 model = emitter.localSpace ? transform.worldMatrix : glm::mat4(1.0f);

    float maxSize = 0.001f;
    for (const ParticleFloatKey& key : emitter.sizeOverLifetime)
        maxSize = std::max(maxSize, key.value);
    const float aspect = std::max(emitter.aspectRatioMin, emitter.aspectRatioMax);
    maxSize *= std::max(1.0f, aspect);
    if (emitter.primitive == ParticlePrimitive::Mesh)
    {
        const glm::vec3 meshScale = glm::max(emitter.meshScale, glm::vec3(0.001f));
        maxSize *= std::max(meshScale.x, std::max(meshScale.y, meshScale.z));
    }

    const float padding =
        std::max(0.0f, emitter.runtime.cullPadding) + std::max(0.001f, emitter.runtime.effectScale) * maxSize;
    glm::vec3 minValue(std::numeric_limits<float>::max());
    glm::vec3 maxValue(-std::numeric_limits<float>::max());

    for (const ParticleState& particle : runtime.particles)
    {
        const glm::vec3 worldPosition = glm::vec3(model * glm::vec4(particle.position, 1.0f));
        minValue                      = glm::min(minValue, worldPosition - glm::vec3(padding));
        maxValue                      = glm::max(maxValue, worldPosition + glm::vec3(padding));
    }

    runtime.hasBounds    = true;
    runtime.boundsMin    = minValue;
    runtime.boundsMax    = maxValue;
    runtime.boundsCenter = (minValue + maxValue) * 0.5f;
    runtime.boundsRadius = glm::length((maxValue - minValue) * 0.5f);
}

void ParticleEmitterSystem::applyVisibilityPolicy(const ParticleEmitterComponent&  emitter,
                                                  ParticleEmitterRuntimeComponent& runtime,
                                                  const EmitterTransform&          transform,
                                                  const CameraInfo&                camera)
{
    const glm::vec3 center   = runtime.hasBounds ? runtime.boundsCenter : transform.origin;
    runtime.distanceToCamera = camera.viewID == 0 ? 0.0f : glm::length(center - camera.position);

    runtime.lodSpawnScale  = distanceLodScale(runtime.distanceToCamera,
                                              emitter.runtime.lodNearDistance,
                                              emitter.runtime.lodFarDistance,
                                              emitter.runtime.lodMinSpawnScale);
    runtime.lodRenderScale = distanceLodScale(runtime.distanceToCamera,
                                              emitter.runtime.lodNearDistance,
                                              emitter.runtime.lodFarDistance,
                                              emitter.runtime.lodMinRenderScale);

    const float distanceWeight =
        emitter.runtime.maxDrawDistance > 0.0f
            ? glm::clamp(1.0f - runtime.distanceToCamera / emitter.runtime.maxDrawDistance, 0.05f, 1.0f)
            : 1.0f;
    runtime.importanceScore = std::max(0.0f, emitter.runtime.importance) * distanceWeight;

    runtime.visible    = true;
    runtime.cullReason = ParticleCullReason::None;
    if (camera.viewID == 0 || !runtime.hasBounds)
        return;

    if (emitter.runtime.distanceCulling && emitter.runtime.maxDrawDistance > 0.0f &&
        runtime.distanceToCamera - runtime.boundsRadius > emitter.runtime.maxDrawDistance)
    {
        runtime.visible    = false;
        runtime.cullReason = ParticleCullReason::Distance;
        return;
    }

    if (emitter.runtime.frustumCulling &&
        !FrustumCuller::isVisible(camera.frustum, runtime.boundsMin, runtime.boundsMax))
    {
        runtime.visible    = false;
        runtime.cullReason = ParticleCullReason::Frustum;
    }
}

bool ParticleEmitterSystem::detailedMetricsEnabled = false;
