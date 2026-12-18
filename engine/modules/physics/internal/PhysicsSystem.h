#pragma once

#include "ECSSimulationSystem.h"

class PhysicsWorld;

class PhysicsSystem : public ECSSimulationSystem
{
    public:
    explicit PhysicsSystem(PhysicsWorld& physicsWorld);

    void update(const EcsSimulationContext& ctx) override;

    private:
    PhysicsWorld& physicsWorld;
};
