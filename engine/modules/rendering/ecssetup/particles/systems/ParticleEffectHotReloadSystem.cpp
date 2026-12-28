#include "ParticleEffectHotReloadSystem.h"

#include <string>

#include "ECSWorld.h"
#include "ParticleEffectAssetIO.h"
#include "ParticleEffectComponent.h"
#include "ParticleEffectRuntimeComponent.h"
#include "ParticleEffectRegistry.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleProgramCompiler.h"

void ParticleEffectHotReloadSystem::update(const EcsControllerContext& ctx)
{
    auto& registry = ParticleEffectRegistryComponent::ensure(ctx.world);

    for (auto& [path, entry] : registry.effects)
        entry.checked = false;

    auto& commands = ctx.world.commands();
    ctx.world.forEach<ParticleEffectRuntimeComponent>(
        [&](Entity entity, const ParticleEffectRuntimeComponent& runtime)
        {
            // In-memory editor previews have no file binding.
            if (!runtime.path.empty() && !ctx.world.hasComponent<ParticleEffectComponent>(entity))
                commands.removeComponent<ParticleEffectRuntimeComponent>(entity);
        });
    ctx.world.forEach<ParticleEffectComponent>(
        [&](Entity entity, const ParticleEffectComponent& effect)
        {
            const auto& entry = registry.requireEffect(effect.effectPath);

            const bool                     attached = ctx.world.hasComponent<ParticleEffectRuntimeComponent>(entity);
            ParticleEffectRuntimeComponent initial;
            auto& runtime = attached ? ctx.world.getComponent<ParticleEffectRuntimeComponent>(entity) : initial;
            if (runtime.path != effect.effectPath || runtime.version != entry.version)
            {
                runtime.bind(entry.asset, effect, entity.id + 1u);
                runtime.version = entry.version;
            }
            else
                runtime.applyOverrides(entry.asset, effect);
            if (!attached)
                commands.addComponent(entity, initial);
        });

    ctx.world.forEach<ParticleEmitterComponent>(
        [&](Entity entity, ParticleEmitterComponent& emitter)
        {
            if (emitter.effectPath.empty() || !emitter.reloadFromEffect)
                return;
            const auto& entry = registry.resolve(emitter.effectPath);
            if (!entry.loaded)
                return;

            if (ctx.world.hasComponent<ParticleEmitterRuntimeComponent>(entity))
            {
                ParticleEmitterRuntimeComponent& runtime =
                    ctx.world.getComponent<ParticleEmitterRuntimeComponent>(entity);
                if (runtime.appliedEffectVersion == entry.version && runtime.appliedEffectPath == emitter.effectPath &&
                    runtime.appliedEmitterId == emitter.effectEmitterId)
                    return;

                applyEffect(emitter, entry.asset);
                runtime.particles.clear();
                runtime.hasBounds        = false;
                runtime.spawnAccumulator = 0.0f;
                runtime.emitterAge       = 0.0f;
                runtime.burstRepeatCounts.clear();
                runtime.textureID = 0;
                runtime.meshID    = 0;
                runtime.boundTexturePath.clear();
                runtime.boundMeshPath.clear();
                runtime.appliedEffectPath    = emitter.effectPath;
                runtime.appliedEmitterId     = emitter.effectEmitterId;
                runtime.appliedEffectVersion = entry.version;
                return;
            }
            applyEffect(emitter, entry.asset);
        });
}

void ParticleEffectHotReloadSystem::applyEffect(ParticleEmitterComponent& target, const ParticleEffectAsset& asset)
{
    const std::string effectPath       = target.effectPath;
    const std::string effectEmitterId  = target.effectEmitterId;
    const uint32_t    randomSeed       = target.randomSeed;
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
