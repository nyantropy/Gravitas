#pragma once

#include <memory>

class ECSWorld;

namespace gts::ecs
{
    class WorldStorage
    {
        protected:
        constexpr WorldStorage()                     = default;
        WorldStorage(const WorldStorage&)            = delete;
        WorldStorage& operator=(const WorldStorage&) = delete;

        void* lookup(const ECSWorld& world) const;
        void  attach(ECSWorld& world, std::unique_ptr<void, void (*)(void*)> state) const;
    };

    // Each owner declares a private, static slot. Only its address identifies the entry.
    template <typename State> class WorldSlot final : private WorldStorage
    {
        public:
        const State* find(const ECSWorld& world) const
        {
            return static_cast<const State*>(lookup(world));
        }

        State& get(ECSWorld& world) const
        {
            if (auto* existing = static_cast<State*>(lookup(world)))
                return *existing;
            auto   state  = std::make_unique<State>();
            State& result = *state;
            attach(world,
                   {state.release(),
                    [](void* value)
                    {
                        delete static_cast<State*>(value);
                    }});
            return result;
        }
    };
} // namespace gts::ecs
