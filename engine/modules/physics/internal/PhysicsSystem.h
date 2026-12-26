#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include "ECSSimulationSystem.h"

class PhysicsWorld;

class PhysicsSystem : public ECSSimulationSystem
{
    public:
    explicit PhysicsSystem(PhysicsWorld& physicsWorld);

    void update(const EcsSimulationContext& ctx) override;

    private:
    PhysicsWorld&                                    physicsWorld;
    std::vector<std::pair<std::size_t, std::size_t>> candidates;
};
