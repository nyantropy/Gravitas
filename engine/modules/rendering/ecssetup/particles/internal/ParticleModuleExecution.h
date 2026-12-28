#pragma once

#include <vector>

#include "ParticleModuleAuthoring.h"

namespace gts::particles
{
    void orderParticleModules(std::vector<const ParticleModuleInstance*>& plan);
    void applyParticleModuleExecutionPlan(const std::vector<const ParticleModuleInstance*>& plan,
                                          ParticleEmitterComponent&                         emitter);
} // namespace gts::particles
