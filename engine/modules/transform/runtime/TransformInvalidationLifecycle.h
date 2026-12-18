#pragma once

#include "Entity.h"

class ECSWorld;

namespace gts::transform
{
    using WorldTransformPublishedCallback = void (*)(ECSWorld&, Entity);

    void registerWorldTransformPublishedCallback(ECSWorld& world, WorldTransformPublishedCallback callback);
} // namespace gts::transform
