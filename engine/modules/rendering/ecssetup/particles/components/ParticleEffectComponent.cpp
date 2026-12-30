#include "ParticleEffectComponent.h"

#include "ECSWorld.h"
#include "ParticleEmitterComponent.h"
#include "ParticleEffectRuntimeComponent.h"
#include "ParticleEffectRegistry.h"

void ParticleEffectComponent::preload(ECSWorld& world) const
{
    ParticleEffectRegistryComponent::ensure(world).requireEffect(effectPath);
}

namespace gts::rendering
{
    void visitParticleEmitters(const ECSWorld&                                             world,
                               Entity                                                      entity,
                               const std::function<void(const ParticleEmitterComponent&)>& visit)
    {
        if (world.hasComponent<ParticleEmitterComponent>(entity))
            visit(world.getComponent<ParticleEmitterComponent>(entity));
        if (world.hasComponent<ParticleEffectRuntimeComponent>(entity))
            for (const auto& layer : world.getComponent<ParticleEffectRuntimeComponent>(entity).layers)
                visit(layer.descriptor);
    }
} // namespace gts::rendering
