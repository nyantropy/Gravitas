#pragma once

#include "ECSControllerSystem.h"

class RenderObjectLifecycleSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
