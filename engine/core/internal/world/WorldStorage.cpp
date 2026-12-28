#include "WorldStorage.h"

#include <algorithm>
#include <utility>

#include "ECSWorld.h"

namespace gts::ecs
{
    void* WorldStorage::lookup(const ECSWorld& world) const
    {
        const auto& entries = world.teardownCallbacks.callbacks;
        const auto  found   = std::ranges::find(entries, this, &ECSWorld::TeardownEntry::owner);
        return found == entries.end() ? nullptr : found->state.get();
    }

    void WorldStorage::attach(ECSWorld& world, std::unique_ptr<void, void (*)(void*)> state) const
    {
        world.teardownCallbacks.callbacks.push_back({nullptr, this, std::move(state)});
    }
} // namespace gts::ecs
