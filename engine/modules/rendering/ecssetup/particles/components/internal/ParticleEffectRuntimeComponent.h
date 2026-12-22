#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ParticleEmitterComponent.h"
#include "ParticleEmitterRuntimeComponent.h"

struct ParticleEffectAsset;
struct ParticleEffectComponent;

struct ParticleEffectRuntimeComponent
{
    struct Layer
    {
        size_t                          sourceIndex;
        ParticleEmitterComponent        descriptor;
        ParticleEmitterRuntimeComponent runtime;
    };

    std::vector<Layer> layers;
    std::string        path;
    uint64_t           version = 0;

    void bind(const ParticleEffectAsset& asset, const ParticleEffectComponent& effect, uint32_t entitySeed);
    void applyOverrides(const ParticleEffectAsset& asset, const ParticleEffectComponent& effect);
};
