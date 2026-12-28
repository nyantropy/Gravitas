#pragma once

#include "ECSControllerSystem.h"

class ParticleEffectHotReloadSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
