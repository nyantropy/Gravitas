#include "MaterialRuntimeRegistry.h"

#include <memory>

#include "WorldStorage.h"
#include "MaterialRuntime.h"
#include "SharedSurfaceMaterialCache.h"

namespace gts::rendering
{
    namespace
    {
        struct MaterialWorldState
        {
            std::unique_ptr<MaterialRuntime> runtime;
            SharedSurfaceMaterialCache       sharedSurfaceMaterials;
        };

        // Static worlds may outlive this storage during process shutdown.
        constexpr ecs::WorldSlot<MaterialWorldState> materials;
    } // namespace

    MaterialRuntime& materialRuntime(ECSWorld& world)
    {
        auto& state = materials.get(world);
        if (!state.runtime)
            state.runtime = std::make_unique<MaterialRuntime>();
        return *state.runtime;
    }

    const MaterialRuntime* findMaterialRuntime(const ECSWorld& world)
    {
        const auto* state = materials.find(world);
        return state ? state->runtime.get() : nullptr;
    }

    // Static worlds may outlive this storage during process shutdown.
    // Both material stores now use the single teardown callback above.
    // The slot owns both stores in one world teardown entry.
    SharedSurfaceMaterialCache& sharedSurfaceMaterialCache(ECSWorld& world)
    {
        return materials.get(world).sharedSurfaceMaterials;
    }
} // namespace gts::rendering
