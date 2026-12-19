#pragma once

#include "ECSControllerSystem.h"

class QuadMeshBindingSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
