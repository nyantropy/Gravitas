#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>

#include "CollisionEvent.h"
#include "IGtsPhysicsModule.h"
#include "PhysicsDiagnostics.h"

class PhysicsWorld final : public IGtsPhysicsModule
{
    public:
    const std::vector<CollisionEvent>& getCollisions() const override;

    private:
    friend class PhysicsSystem;
    friend void gts::physics::recordPhysicsDebugProfile(IGtsPhysicsModule&, std::size_t, std::size_t, double);

    struct ProfileStats
    {
        uint64_t frameIndex           = 0;
        uint64_t simulationUpdates    = 0;
        uint64_t debugUpdates         = 0;
        size_t   totalEntities        = 0;
        size_t   physicsEntities      = 0;
        size_t   colliderCount        = 0;
        size_t   broadPhaseChecks     = 0;
        size_t   broadPhaseCandidates = 0;
        size_t   collisionsDetected   = 0;
        size_t   debugColliderCount   = 0;
        size_t   debugSegmentCount    = 0;
        double   collectionMs         = 0.0;
        double   broadPhaseMs         = 0.0;
        double   narrowPhaseMs        = 0.0;
        double   debugRenderMs        = 0.0;
    };

    void printProfileAtInterval() const;

    std::vector<CollisionEvent> collisions;
    ProfileStats                profileStats;
};
