#include "PhysicsWorld.h"

#include <cstdio>

const std::vector<CollisionEvent>& PhysicsWorld::getCollisions() const
{
    return collisions;
}

void PhysicsWorld::printProfileAtInterval() const
{
    if (profileStats.frameIndex == 0 || (profileStats.frameIndex % 60u) != 0u)
        return;

    std::printf("[physics] frame=%llu sim=%llu debug=%llu entities=%zu physics=%zu colliders=%zu "
                "checks=%zu candidates=%zu collisions=%zu debugColliders=%zu debugSegments=%zu "
                "collection=%.3fms broad=%.3fms narrow=%.3fms debug=%.3fms\n",
                static_cast<unsigned long long>(profileStats.frameIndex),
                static_cast<unsigned long long>(profileStats.simulationUpdates),
                static_cast<unsigned long long>(profileStats.debugUpdates),
                profileStats.totalEntities,
                profileStats.physicsEntities,
                profileStats.colliderCount,
                profileStats.broadPhaseChecks,
                profileStats.broadPhaseCandidates,
                profileStats.collisionsDetected,
                profileStats.debugColliderCount,
                profileStats.debugSegmentCount,
                profileStats.collectionMs,
                profileStats.broadPhaseMs,
                profileStats.narrowPhaseMs,
                profileStats.debugRenderMs);
}
