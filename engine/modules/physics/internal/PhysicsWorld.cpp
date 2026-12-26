#include "PhysicsWorld.h"

#include <cstdio>
#include <cstddef>

#include "CapsuleSweep.h"
#include "ColliderShape.h"
#include "PhysicsRaycast.h"

const std::vector<CollisionEvent>& PhysicsWorld::getCollisions() const
{
    return collisions;
}

std::optional<gts::physics::CapsuleSweepHit> PhysicsWorld::sweepCapsule(const gts::physics::ColliderShape& capsule,
                                                                        const glm::mat4&                   world,
                                                                        const glm::dvec3&                  displacement,
                                                                        Entity                             ignore) const
{
    using namespace gts::physics;
    CapsuleSweep sweep(capsule, world, displacement);
    if (capsule.role == ColliderRole::Trigger)
        return std::nullopt;

    std::optional<CapsuleSweepHit> hit;
    for (const auto& body : bodies)
    {
        if (body.entity == ignore)
            continue;
        const auto entry = rayBoundsEntry(sweep.start.center,
                                          displacement,
                                          body.minimum - sweep.start.halfBounds,
                                          body.maximum + sweep.start.halfBounds);
        if (!entry || *entry > sweep.fraction)
            continue;

        for (std::size_t i = body.first; i < body.end; ++i)
        {
            if (!sweep.test(shapes[i]))
                continue;
            const auto& contact = *sweep.contact;
            hit                 = CapsuleSweepHit{body.entity,
                                                  i - body.first,
                                                  sweep.fraction,
                                                  contact.pointA,
                                                  contact.normal,
                                                  contact.penetrationDepth()};
        }
    }
    return hit;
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
