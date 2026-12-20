#pragma once

#include "ECSControllerSystem.h"

class PhysicsDebugRenderer : public ECSControllerSystem
{
    public:
    explicit PhysicsDebugRenderer(bool enabled = true);

    void update(const EcsControllerContext& ctx) override;

    private:
    bool enabled = true;
};
