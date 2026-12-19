#pragma once

#include <limits>
#include <vector>

#include "ECSWorld.h"

// Per-world render invalidation queues used to avoid full ECS scans in the
// transform upload and snapshot extraction hot paths.
#include "RenderLifecycleState.h"

namespace gts::rendering
{

    void resetRenderInvalidationState(ECSWorld& world);

    bool validInvalidationEntity(Entity entity);

    void ensureRenderQueueFlagCapacity(std::vector<uint8_t>& flags, EntityId id);

    void queueRenderSnapshotDirty(ECSWorld& world, Entity entity);

    void clearSnapshotDirtyQueue(RenderInvalidationState& state);
} // namespace gts::rendering
