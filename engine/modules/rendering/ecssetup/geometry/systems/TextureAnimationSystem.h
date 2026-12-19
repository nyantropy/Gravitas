#pragma once

#include "ECSControllerSystem.h"

class TextureAnimationSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
