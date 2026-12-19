#include "DynamicMeshComponent.h"

#include <limits>

#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"

namespace gts::rendering
{
    void markDynamicMeshChanged(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<DynamicMeshComponent>(entity))
        {
            DynamicMeshComponent& mesh = world.getComponent<DynamicMeshComponent>(entity);
            mesh.geometryVersion =
                mesh.geometryVersion == std::numeric_limits<uint64_t>::max() ? 1 : mesh.geometryVersion + 1;
        }
        queueDynamicMeshGeometryRefresh(world, entity);
    }
} // namespace gts::rendering
