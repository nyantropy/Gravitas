#include "ParticleEmitterSystem.h"

#include "IResourceProvider.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <limits>
#include <string>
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
#include "ParticleFrameDataComponent.h"
#include "ActiveCameraViewSystem.h"
#include "ThreadPool.h"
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
    CameraInfo camera;
    if (const auto* active = ActiveCameraViewSystem::activeCamera(ctx.world))
    {
        camera.viewID     = active->viewID;
        const auto& view  = active->viewMatrix;
        camera.viewLinear = glm::mat3(view);
        camera.depthRow   = {view[0].z, view[1].z, view[2].z, view[3].z};
        camera.frustum    = FrustumCuller::extractPlanesFromMatrix(active->projMatrix * view);
        camera.position   = active->worldPosition;
    }

    BudgetFrame budgetFrame;
    budgetFrame.maxSimulatedParticles = budget.maxSimulatedParticles;
    budgetFrame.maxSpawnedPerFrame    = budget.maxSpawnedPerFrame;

    size_t     emitterCount = 0;
    const auto countBudget  = [&](const ParticleEmitterComponent& emitter)
    {
        ++emitterCount;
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

    alphaParticles.clear();
    additiveParticles.clear();
    alphaMeshParticles.clear();
    additiveMeshParticles.clear();

    const auto simulationTransform = [](const WorldTransformComponent& worldTransform)
    {
        EmitterTransform emitterTransform;
        emitterTransform.worldMatrix = worldTransform.matrix;
        emitterTransform.worldLinear = glm::mat3(worldTransform.matrix);
        emitterTransform.origin      = gts::transform::worldPositionFromMatrix(worldTransform.matrix);
        return emitterTransform;
    };

    struct EmitterWork
    {
        const ParticleEmitterComponent&  emitter;
        ParticleEmitterRuntimeComponent& runtime;
        EmitterTransform                 transform;
        Metrics                          timings{};
        std::exception_ptr               error{};
    };
    // Only borrow components for this update. Resource requests stay on the world thread.
    std::vector<EmitterWork> work;
    work.reserve(emitterCount);
    size_t     activeParticles = 0;
    const auto gather          = [&](const ParticleEmitterComponent&  emitter,
                                     ParticleEmitterRuntimeComponent& runtime,
                                     const EmitterTransform&          transform)
    {
        if (IResourceProvider* resources = gts::rendering::controllerContext(ctx).resources)
        {
            static const std::string fallbackTexture =
                GraphicsConstants::ENGINE_RESOURCES + "/textures/engine_particle_fallback.png";
            const auto& texturePath = emitter.texturePath.empty() ? fallbackTexture : emitter.texturePath;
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
        activeParticles += runtime.particles.size();
        work.push_back({emitter, runtime, transform});
    };
    ctx.world.forEach<ParticleEmitterComponent, ParticleEmitterRuntimeComponent, WorldTransformComponent>(
        [&](Entity,
            const ParticleEmitterComponent&  emitter,
            ParticleEmitterRuntimeComponent& runtime,
            const WorldTransformComponent&   transform)
        {
            gather(emitter, runtime, simulationTransform(transform));
        });
    ctx.world.forEach<ParticleEffectRuntimeComponent, WorldTransformComponent>(
        [&](Entity, ParticleEffectRuntimeComponent& effect, const WorldTransformComponent& transform)
        {
            const auto emitterTransform = simulationTransform(transform);
            for (auto& layer : effect.layers)
                gather(layer.descriptor, layer.runtime, emitterTransform);
        });
    if (detailed)
        metrics.setupCpuMs = elapsedMs(stageStart, Clock::now());

    outputs.resize(work.size());
    const auto simulate = [&](uint32_t index)
    {
        const auto& emitter          = work[index].emitter;
        auto&       runtime          = work[index].runtime;
        const auto& emitterTransform = work[index].transform;
        auto&       timings          = work[index].timings;
        auto&       output           = outputs[index];
        output.sprites.clear();
        output.meshes.clear();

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
            timings.policyCpuMs += elapsedMs(policyStart, Clock::now());

        const float emitterDt       = runtime.playbackPaused ? 0.0f : dt * std::max(0.0f, runtime.playbackTimeScale);
        const auto  simulationStart = detailed ? Clock::now() : Clock::time_point{};

        updateEmitter(emitter, runtime, emitterTransform, emitterDt, policy);
        if (detailed)
            timings.simulationCpuMs += elapsedMs(simulationStart, Clock::now());

        const auto boundsStart = detailed ? Clock::now() : Clock::time_point{};

        output.refreshRuntimeBounds(emitter, runtime, emitterTransform);
        applyVisibilityPolicy(emitter, runtime, emitterTransform, camera);
        if (detailed)
            timings.boundsVisibilityCpuMs += elapsedMs(boundsStart, Clock::now());

        if (camera.viewID == 0 || runtime.textureID == 0 || !runtime.visible)
            return;
        const auto extractionStart = detailed ? Clock::now() : Clock::time_point{};

        output.extractEmitter(emitter, runtime, emitterTransform, camera);
        if (detailed)
            timings.extractionCpuMs += elapsedMs(extractionStart, Clock::now());
    };

    const auto count = static_cast<uint32_t>(work.size());
    // For small effects dispatch costs more than the work it splits.
    constexpr size_t ParallelParticleThreshold = 256;
    if (count > 1 && activeParticles >= ParallelParticleThreshold)
    {
        static thread_local ThreadPool workers(std::min(3u, ThreadPool::defaultThreadCount()));
        workers.parallelFor(count,
                            [&](uint32_t i)
                            {
                                try
                                {
                                    simulate(i);
                                }
                                catch (...)
                                {
                                    work[i].error = std::current_exception();
                                }
                            });
    }
    else
    {
        for (uint32_t i = 0; i < count; ++i)
            simulate(i);
    }

    // Preserve traversal order for equal sort keys, render budgets and diagnostics.
    frameData.emitterCount = count;
    for (uint32_t i = 0; i < count; ++i)
    {
        const auto& item = work[i];
        if (item.error)
            std::rethrow_exception(item.error);
        // Per-stage metrics sum emitter work. Total time measures the joined frame.
        if (detailed)
        {
            metrics.policyCpuMs += item.timings.policyCpuMs;
            metrics.simulationCpuMs += item.timings.simulationCpuMs;
            metrics.boundsVisibilityCpuMs += item.timings.boundsVisibilityCpuMs;
            metrics.extractionCpuMs += item.timings.extractionCpuMs;
        }
        const auto& runtime = item.runtime;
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
            continue;
        if (!runtime.visible)
        {
            frameData.culledEmitterCount += 1;
            budget.culledEmitters += 1u;
            continue;
        }

        frameData.visibleEmitterCount += 1;
        const auto& output   = outputs[i];
        const bool  additive = item.emitter.blend == ParticleBlendMode::Additive;
        auto&       sprites  = additive ? additiveParticles : alphaParticles;
        auto&       meshes   = additive ? additiveMeshParticles : alphaMeshParticles;
        if (!output.sprites.empty())
            sprites.insert(sprites.end(), output.sprites.begin(), output.sprites.end());
        if (!output.meshes.empty())
            meshes.insert(meshes.end(), output.meshes.begin(), output.meshes.end());
    }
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

void ParticleEmitterSystem::EmitterOutput::refreshRuntimeBounds(const ParticleEmitterComponent&  emitter,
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

    // Only the three spatial rows contribute to bounds and draw positions.
    const auto  worldRows = glm::transpose(transform.worldMatrix);
    const auto& rowX      = worldRows[0];
    const auto& rowY      = worldRows[1];
    const auto& rowZ      = worldRows[2];
    const auto  count     = runtime.particles.size();
    if (worldPositions.size() < count)
        worldPositions.resize(count);
    const auto* particles = runtime.particles.data();
    auto*       positions = worldPositions.data();
    for (size_t i = 0; i < count; ++i)
    {
        const auto& particle = particles[i];
        auto&       position = positions[i];
        if (emitter.localSpace)
        {
            position.x = ParticleEmitterMath::projectPoint(rowX, particle.position);
            position.y = ParticleEmitterMath::projectPoint(rowY, particle.position);
            position.z = ParticleEmitterMath::projectPoint(rowZ, particle.position);
        }
        else
            position = particle.position;

        minValue.x = std::min(minValue.x, position.x);
        minValue.y = std::min(minValue.y, position.y);
        minValue.z = std::min(minValue.z, position.z);
        maxValue.x = std::max(maxValue.x, position.x);
        maxValue.y = std::max(maxValue.y, position.y);
        maxValue.z = std::max(maxValue.z, position.z);
    }

    runtime.hasBounds    = true;
    runtime.boundsMin    = minValue - padding;
    runtime.boundsMax    = maxValue + padding;
    runtime.boundsCenter = (runtime.boundsMin + runtime.boundsMax) * 0.5f;
    runtime.boundsRadius = glm::length((runtime.boundsMax - runtime.boundsMin) * 0.5f);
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
