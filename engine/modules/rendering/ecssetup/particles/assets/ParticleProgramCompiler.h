#pragma once

#include "ParticleEffectAsset.h"

namespace gts::particles
{
    ParticleCompiledParticleProgram compileParticleEffectEmitter(const ParticleEffectEmitter& emitter);
    void                            compileParticleEffectAsset(ParticleEffectAsset& asset);
    const ParticleEmitterComponent& compiledParticleRuntimeDescriptor(const ParticleEffectEmitter& emitter);
} // namespace gts::particles
