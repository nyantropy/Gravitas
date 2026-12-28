#include "TransformInvalidationLifecycle.h"

#include <algorithm>
#include <cstddef>

#include "WorldStorage.h"
#include "TransformWorldState.h"

namespace gts::transform
{
    TransformWorldState& transformWorldState(ECSWorld& world)
    {
        // A static world may outlive the registries during process shutdown.
        // Do not leave lazily created state without a teardown owner.
        static constexpr ecs::WorldSlot<TransformWorldState> state;
        return state.get(world);
    }

    void registerWorldTransformPublishedCallback(ECSWorld& world, WorldTransformPublishedCallback callback)
    {
        if (callback == nullptr)
            return;

        auto& callbacks = transformWorldState(world).publicationCallbacks;
        if (std::find(callbacks.begin(), callbacks.end(), callback) == callbacks.end())
            callbacks.push_back(callback);
    }

    void queueTransformDirty(ECSWorld& world, Entity entity)
    {
        if (entity == INVALID_ENTITY)
            return;

        TransformWorldState& state = transformWorldState(world);
        const size_t         index = static_cast<size_t>(entity.id);
        if (index >= state.transformDirtyFlags.size())
            state.transformDirtyFlags.resize(index + 1, 0);
        if (state.transformDirtyFlags[index] != 0)
            return;

        state.transformDirtyFlags[index] = 1;
        state.transformDirtyEntities.push_back(entity.id);
    }
} // namespace gts::transform
