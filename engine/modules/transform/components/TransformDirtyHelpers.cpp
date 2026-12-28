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

    namespace
    {
        void invalidate(ECSWorld& world, Entity entity, TransformComponent& transform)
        {
            transform.version = nextTransformVersion(transform.version);
            queueTransformDirty(world, entity);
        }
    } // namespace

    void setLocalPosition(ECSWorld& world, Entity entity, const glm::vec3& position)
    {
        auto& transform    = world.getComponent<TransformComponent>(entity);
        transform.position = position;
        invalidate(world, entity, transform);
    }

    void markDirty(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<TransformComponent>(entity))
            invalidate(world, entity, world.getComponent<TransformComponent>(entity));
        else
            queueTransformDirty(world, entity);
    }
} // namespace gts::transform
