#include "TransformInvalidationLifecycle.h"

#include <algorithm>
#include <cstddef>
#include <unordered_map>

#include "ECSWorld.h"
#include "TransformWorldState.h"

namespace gts::transform
{
    namespace
    {
        struct TransformWorldRegistry;
        TransformWorldRegistry* liveRegistry = nullptr;

        struct TransformWorldRegistry
        {
            std::unordered_map<const ECSWorld*, TransformWorldState> worlds;

            TransformWorldRegistry()
            {
                liveRegistry = this;
            }

            ~TransformWorldRegistry()
            {
                liveRegistry = nullptr;
            }
        };

    } // namespace

    void releaseTransformWorldState(ECSWorld& world) noexcept
    {
        // A static world may outlive the registries during process shutdown.
        if (liveRegistry == nullptr)
            return;
        liveRegistry->worlds.erase(&world);
    }

    TransformWorldState& transformWorldState(ECSWorld& world)
    {
        static TransformWorldRegistry registry;
        auto&                         worlds   = registry.worlds;
        const auto                    existing = worlds.find(&world);
        if (existing != worlds.end())
            return existing->second;

        // Do not leave lazily created state without a teardown owner.
        world.registerTeardownCallback(releaseTransformWorldState);
        return worlds.try_emplace(&world).first->second;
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
