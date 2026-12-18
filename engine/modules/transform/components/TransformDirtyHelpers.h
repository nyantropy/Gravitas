#pragma once

#include <cstdint>

#include "Entity.h"

class ECSWorld;

namespace gts::transform
{
    uint32_t nextTransformVersion(uint32_t version);

    void markDirty(ECSWorld& world, Entity entity);
} // namespace gts::transform
