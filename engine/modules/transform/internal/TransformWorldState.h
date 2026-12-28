#pragma once

#include <cstdint>
#include <vector>

#include "Entity.h"
#include "TransformInvalidationLifecycle.h"
#include "TransformWorldResolver.h"

class ECSWorld;

namespace gts::transform
{
    struct TransformWorldState
    {
        TransformResolveMetrics                      controllerMetrics;
        std::vector<EntityId>                        transformDirtyEntities;
        std::vector<uint8_t>                         transformDirtyFlags;
        std::vector<WorldTransformPublishedCallback> publicationCallbacks;
    };

    TransformWorldState& transformWorldState(ECSWorld& world);
    void                 releaseTransformWorldState(ECSWorld& world) noexcept;
    void                 queueTransformDirty(ECSWorld& world, Entity entity);
} // namespace gts::transform
