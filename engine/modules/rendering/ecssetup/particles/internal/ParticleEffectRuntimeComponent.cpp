#include "ParticleEffectRuntimeComponent.h"

#include "ParticleEffectAsset.h"
#include "ParticleEffectComponent.h"
#include "ParticleProgramCompiler.h"

void ParticleEffectRuntimeComponent::bind(const ParticleEffectAsset&     asset,
                                          const ParticleEffectComponent& effect,
                                          uint32_t                       entitySeed)
{
    path = effect.effectPath;
    layers.clear();
    layers.reserve(asset.emitters.size());
    for (size_t i = 0; i < asset.emitters.size(); ++i)
    {
        const auto& source     = asset.emitters[i];
        const auto& descriptor = gts::particles::compiledParticleRuntimeDescriptor(source);
        if (!descriptor.enabled || !source.compiledProgram.valid)
            continue;

        auto&      layer = layers.emplace_back(i, descriptor, ParticleEmitterRuntimeComponent{});
        const auto seed  = effect.randomSeed.value_or(descriptor.randomSeed);
        // Keep single-emitter playback stable and give duplicated layers distinct random streams.
        layer.runtime.rngState = (seed == 0 ? entitySeed : seed) + static_cast<uint32_t>(i) * 0x9e3779b9u;
    }
    applyOverrides(asset, effect);
}

void ParticleEffectRuntimeComponent::applyOverrides(const ParticleEffectAsset&     asset,
                                                    const ParticleEffectComponent& effect)
{
    for (auto& layer : layers)
    {
        const auto& source       = gts::particles::compiledParticleRuntimeDescriptor(asset.emitters[layer.sourceIndex]);
        auto&       emitter      = layer.descriptor;
        emitter.enabled          = effect.enabled;
        emitter.intensity        = effect.intensityOverride.value_or(source.intensity) * effect.intensityScale;
        emitter.emissionStrength = source.emissionStrength * effect.emissionStrength;
        emitter.boxExtents       = source.boxExtents * effect.boxExtentsScale;
        emitter.emissionRate     = source.emissionRate * effect.emissionRateScale;
        emitter.baseTint         = effect.tintOverride.value_or(source.baseTint);
        emitter.initialVelocity  = effect.velocityOverride.value_or(source.initialVelocity);
    }
}
