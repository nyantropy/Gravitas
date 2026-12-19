#include "RenderInvalidationLifecycle.h"

namespace gts::rendering
{
    void resetRenderInvalidationState(ECSWorld& world)
    {
        renderInvalidationState(world) = {};
    }

    bool validInvalidationEntity(Entity entity)
    {
        return entity.id != std::numeric_limits<EntityId>::max();
    }

    void ensureRenderQueueFlagCapacity(std::vector<uint8_t>& flags, EntityId id)
    {
        const size_t index = static_cast<size_t>(id);
        if (index >= flags.size())
            flags.resize(index + 1, 0);
    }

    void queueRenderSnapshotDirty(ECSWorld& world, Entity entity)
    {
        if (!validInvalidationEntity(entity))
            return;

        RenderInvalidationState& state = renderInvalidationState(world);
        ensureRenderQueueFlagCapacity(state.snapshotDirtyFlags, entity.id);
        uint8_t& queued = state.snapshotDirtyFlags[static_cast<size_t>(entity.id)];
        if (queued != 0)
            return;

        queued = 1;
        state.snapshotDirtyEntities.push_back(entity.id);
    }

    void clearSnapshotDirtyQueue(RenderInvalidationState& state)
    {
        for (EntityId id : state.snapshotDirtyEntities)
        {
            const size_t index = static_cast<size_t>(id);
            if (index < state.snapshotDirtyFlags.size())
                state.snapshotDirtyFlags[index] = 0;
        }
        state.snapshotDirtyEntities.clear();
    }
} // namespace gts::rendering
