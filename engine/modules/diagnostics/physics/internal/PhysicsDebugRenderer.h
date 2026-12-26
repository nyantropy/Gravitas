#pragma once

#include <vector>

#include "ECSControllerSystem.h"
#include "PhysicsDiagnostics.h"

class PhysicsDebugRenderer : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;

    private:
    std::vector<gts::physics::ColliderLine> lines;
};
