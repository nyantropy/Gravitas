#pragma once

#include <cstddef>

class IGtsPhysicsModule;

namespace gts::physics
{
    void recordPhysicsDebugProfile(IGtsPhysicsModule& physics,
                                   std::size_t        colliderCount,
                                   std::size_t        segmentCount,
                                   double             debugRenderMs);
}
