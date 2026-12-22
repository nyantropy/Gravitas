#include "ParticleEffectHotReloadSystem.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "ECSWorld.h"
#include "ParticleEffectAssetIO.h"
#include "ParticleEffectComponent.h"
#include "ParticleEffectRuntimeComponent.h"
#include "ParticleEffectRegistry.h"
#include "ParticleEmitterRuntimeComponent.h"
#include "ParticleProgramCompiler.h"

void ParticleEffectHotReloadSystem::update(const EcsControllerContext& ctx)
{
    ParticleEffectRegistryComponent& registry = ctx.world.hasAny<ParticleEffectRegistryComponent>()
                                                    ? ctx.world.getSingleton<ParticleEffectRegistryComponent>()
                                                    : ctx.world.createSingleton<ParticleEffectRegistryComponent>();

    for (auto& [path, entry] : registry.effects)
        entry.checked = false;

    const auto resolve = [&](const std::string& path) -> const ParticleEffectRegistryEntry&
    {
        auto& entry = registry.effects[path];
        if (entry.checked)
            return entry;

        entry.checked = true;
        std::error_code error;
        const auto      lastWrite = std::filesystem::last_write_time(path, error);
        if (error || (entry.loaded && entry.lastWriteTime == lastWrite))
            return entry;

        ParticleEffectAsset loaded;
        if (gts::particles::loadParticleEffectAsset(path, loaded))
        {
            entry.asset         = std::move(loaded);
            entry.lastWriteTime = lastWrite;
            entry.loaded        = true;
            ++entry.version;
        }
        return entry;
    };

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
            const auto& entry = resolve(effect.effectPath);
            if (!entry.loaded)
                throw std::runtime_error("Cannot load particle effect: " + effect.effectPath);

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
            const auto& entry = resolve(emitter.effectPath);
            if (!entry.loaded)
                return;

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
