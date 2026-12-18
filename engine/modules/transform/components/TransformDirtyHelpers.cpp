#include "TransformDirtyHelpers.h"

#include <limits>

#include "ECSWorld.h"
#include "TransformComponent.h"
#include "TransformWorldState.h"

namespace gts::transform
{
    uint32_t nextTransformVersion(uint32_t version)
    {
        return version == std::numeric_limits<uint32_t>::max() ? 1 : version + 1;
    }

    void markDirty(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<TransformComponent>(entity))
        {
            TransformComponent& transform = world.getComponent<TransformComponent>(entity);
            transform.version             = nextTransformVersion(transform.version);
        }

        queueTransformDirty(world, entity);
    }
} // namespace gts::transform
