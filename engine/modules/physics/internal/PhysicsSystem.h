#pragma once

#include <cstddef>
#include <utility>
#include <vector>

#include "ECSSimulationSystem.h"
#include "Entity.h"
#include "GlmConfig.h"
#include "ResolvedColliderShape.h"

class PhysicsWorld;

class PhysicsSystem : public ECSSimulationSystem
{
    public:
    explicit PhysicsSystem(PhysicsWorld& physicsWorld);

    void update(const EcsSimulationContext& ctx) override;

    private:
    struct Body
    {
        Entity      entity;
        bool        dynamic;
        std::size_t first;
        std::size_t end;
        glm::dvec3  minimum;
        glm::dvec3  maximum;
    };

    PhysicsWorld&                                    physicsWorld;
    std::vector<Body>                                bodies;
    std::vector<gts::physics::ResolvedColliderShape> shapes;
    std::vector<std::pair<std::size_t, std::size_t>> candidates;
};
