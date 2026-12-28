#pragma once

#include "ParticleEffectAsset.h"

namespace gts::particles
{
    ParticleCompiledParticleProgram compileParticleEffectEmitter(const ParticleEffectEmitter& emitter);
    void                            compileParticleEffectAsset(ParticleEffectAsset& asset);
} // namespace gts::particles
