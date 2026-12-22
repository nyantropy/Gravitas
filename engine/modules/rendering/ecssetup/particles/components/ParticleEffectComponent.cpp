#include "ParticleEffectComponent.h"

#include "ParticleEffectRegistry.h"

void ParticleEffectComponent::preload(ECSWorld& world) const
{
    ParticleEffectRegistryComponent::ensure(world).requireEffect(effectPath);
}
