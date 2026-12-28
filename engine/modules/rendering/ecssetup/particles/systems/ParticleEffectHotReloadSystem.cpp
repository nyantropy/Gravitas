#include "ParticleEffectHotReloadSystem.h"

#include "ECSWorld.h"
#include "ParticleEffectAssetIO.h"
#include "ParticleEffectComponent.h"
#include "ParticleEffectRuntimeComponent.h"
#include "ParticleEffectRegistry.h"
#include "ParticleEmitterRuntimeComponent.h"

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

            auto* runtime = ctx.world.hasComponent<ParticleEmitterRuntimeComponent>(entity)
                                ? &ctx.world.getComponent<ParticleEmitterRuntimeComponent>(entity)
                                : nullptr;
            if (runtime && runtime->appliedEffectVersion == entry.version &&
                runtime->appliedEffectPath == emitter.effectPath && runtime->appliedEmitterId == emitter.effectEmitterId)
                return;

            if (!gts::particles::bindParticleEffectEmitter(entry.asset, emitter.effectPath, emitter) || !runtime)
                return;

            runtime->particles.clear();
            runtime->hasBounds        = false;
            runtime->spawnAccumulator = 0.0f;
            runtime->emitterAge       = 0.0f;
            runtime->burstRepeatCounts.clear();
            runtime->textureID = 0;
            runtime->meshID    = 0;
            runtime->boundTexturePath.clear();
            runtime->boundMeshPath.clear();
            runtime->appliedEffectPath    = emitter.effectPath;
            runtime->appliedEmitterId     = emitter.effectEmitterId;
            runtime->appliedEffectVersion = entry.version;
        });
}
