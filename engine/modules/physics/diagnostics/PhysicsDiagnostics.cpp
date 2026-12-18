#include "PhysicsDiagnostics.h"

#include "PhysicsWorld.h"

namespace gts::physics
{
    void recordPhysicsDebugProfile(IGtsPhysicsModule& physics,
                                   std::size_t        colliderCount,
                                   std::size_t        segmentCount,
                                   double             debugRenderMs)
    {
        auto* world = dynamic_cast<PhysicsWorld*>(&physics);
        if (world == nullptr)
            return;

        ++world->profileStats.debugUpdates;
        world->profileStats.debugColliderCount = colliderCount;
        world->profileStats.debugSegmentCount  = segmentCount;
        world->profileStats.debugRenderMs      = debugRenderMs;
        world->printProfileAtInterval();
    }
} // namespace gts::physics
