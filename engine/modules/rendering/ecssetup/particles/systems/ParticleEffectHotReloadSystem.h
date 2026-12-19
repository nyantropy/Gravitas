#pragma once

#include "ECSControllerSystem.h"

struct ParticleEmitterComponent;
struct ParticleEffectAsset;

class ParticleEffectHotReloadSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;

    private:
    static void applyEffect(ParticleEmitterComponent& target, const ParticleEffectAsset& asset);
};
