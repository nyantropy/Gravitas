#pragma once

#include <cstdint>

#include "Entity.h"
#include "GlmConfig.h"

class ECSWorld;

namespace gts::transform
{
    uint32_t nextTransformVersion(uint32_t version);

    void setLocalPosition(ECSWorld& world, Entity entity, const glm::vec3& position);
    void markDirty(ECSWorld& world, Entity entity);
} // namespace gts::transform
