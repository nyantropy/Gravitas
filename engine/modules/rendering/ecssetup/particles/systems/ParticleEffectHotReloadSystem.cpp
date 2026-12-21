#include "ParticleEffectHotReloadSystem.h"

#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

#include "ECSWorld.h"
#include "ParticleEffectAssetIO.h"
#include "ParticleEffectRegistry.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleProgramCompiler.h"

void ParticleEffectHotReloadSystem::update(const EcsControllerContext& ctx)
{
    ParticleEffectRegistryComponent& registry = ctx.world.hasAny<ParticleEffectRegistryComponent>()
                                                    ? ctx.world.getSingleton<ParticleEffectRegistryComponent>()
                                                    : ctx.world.createSingleton<ParticleEffectRegistryComponent>();

    ctx.world.forEach<ParticleEmitterComponent>(
        [&](Entity entity, ParticleEmitterComponent& emitter)
        {
            if (emitter.effectPath.empty() || !emitter.reloadFromEffect)
                return;

            std::error_code error;
            if (!std::filesystem::exists(emitter.effectPath, error) || error)
                return;
            const auto lastWrite = std::filesystem::last_write_time(emitter.effectPath, error);
            if (error)
                return;

            ParticleEffectRegistryEntry& entry = registry.effects[emitter.effectPath];
            if (!entry.loaded || entry.lastWriteTime != lastWrite)
            {
                ParticleEffectAsset loaded;
                if (!gts::particles::loadParticleEffectAsset(emitter.effectPath, loaded))
                    return;
                entry.asset         = std::move(loaded);
                entry.lastWriteTime = lastWrite;
                entry.loaded        = true;
                entry.version += 1;
            }

            if (ctx.world.hasComponent<ParticleEmitterRuntimeComponent>(entity))
            {
                ParticleEmitterRuntimeComponent& runtime =
                    ctx.world.getComponent<ParticleEmitterRuntimeComponent>(entity);
                if (runtime.appliedEffectVersion == entry.version)
                    return;

                applyEffect(emitter, entry.asset);
                runtime.particles.clear();
                runtime.spawnAccumulator = 0.0f;
                runtime.emitterAge       = 0.0f;
                runtime.burstRepeatCounts.clear();
                runtime.textureID = 0;
                runtime.meshID    = 0;
                runtime.boundTexturePath.clear();
                runtime.boundMeshPath.clear();
                runtime.appliedEffectVersion = entry.version;
                return;
            }
            applyEffect(emitter, entry.asset);
        });
}

void ParticleEffectHotReloadSystem::applyEffect(ParticleEmitterComponent& target, const ParticleEffectAsset& asset)
{
    const std::string effectPath      = target.effectPath;
    const std::string effectEmitterId = target.effectEmitterId;
    const uint32_t    randomSeed      = target.randomSeed;
    const float       emissionStrength = target.emissionStrength;

    const ParticleEffectEmitter* selected = gts::particles::selectParticleEffectEmitter(asset, effectEmitterId);
    if (selected == nullptr)
        return;

    target                  = gts::particles::compiledParticleRuntimeDescriptor(*selected);
    target.effectPath       = effectPath;
    target.effectEmitterId  = effectEmitterId.empty() ? selected->stableId : effectEmitterId;
    target.randomSeed       = randomSeed;
    target.emissionStrength = emissionStrength;
    target.reloadFromEffect = true;
}
