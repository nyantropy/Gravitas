#include "MaterialRuntimeRegistry.h"

#include <memory>
#include <unordered_map>

#include "ECSWorld.h"
#include "MaterialRuntime.h"
#include "SharedUnlitMaterialCache.h"

namespace gts::rendering
{
    namespace
    {
        struct MaterialWorldState
        {
            std::unique_ptr<MaterialRuntime> runtime;
            SharedUnlitMaterialCache         sharedUnlitMaterials;
        };

        std::unordered_map<const ECSWorld*, MaterialWorldState>& materialWorldStates(ECSWorld* world = nullptr)
        {
            // Static worlds may outlive this storage during process shutdown.
            static bool alive = true;
            struct Registry : std::unordered_map<const ECSWorld*, MaterialWorldState>
            {
                ~Registry()
                {
                    alive = false;
                }
            };
            static Registry registry;
            if (world != nullptr && !registry.contains(world))
            {
                world->registerTeardownCallback(
                    [](ECSWorld& retiringWorld) noexcept
                    {
                        if (alive)
                            registry.erase(&retiringWorld);
                    });
            }
            return registry;
        }
    } // namespace

    MaterialRuntime& materialRuntime(ECSWorld& world)
    {
        auto& state = materialWorldStates(&world)[&world];
        if (!state.runtime)
            state.runtime = std::make_unique<MaterialRuntime>();
        return *state.runtime;
    }

    void resetMaterialRuntime(ECSWorld& world)
    {
        auto&      states = materialWorldStates();
        const auto it     = states.find(&world);
        if (it != states.end())
            it->second.runtime.reset();
    }

    const MaterialRuntime* findMaterialRuntime(const ECSWorld& world)
    {
        const auto& states = materialWorldStates();
        const auto  it     = states.find(&world);
        return it == states.end() ? nullptr : it->second.runtime.get();
    }

    SharedUnlitMaterialCache& sharedUnlitMaterialCache(ECSWorld& world)
    {
        return materialWorldStates(&world)[&world].sharedUnlitMaterials;
    }

    void resetSharedUnlitMaterialCache(ECSWorld& world)
    {
        // Static worlds may outlive this storage during process shutdown.
        // Both material stores now use the single teardown callback above.
        auto&      states = materialWorldStates();
        const auto it     = states.find(&world);
        if (it != states.end())
            it->second.sharedUnlitMaterials.clear();
    }
} // namespace gts::rendering
