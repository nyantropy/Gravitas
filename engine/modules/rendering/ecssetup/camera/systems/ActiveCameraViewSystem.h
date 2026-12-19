#pragma once

#include "ECSControllerSystem.h"

class ActiveCameraViewSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;
};
