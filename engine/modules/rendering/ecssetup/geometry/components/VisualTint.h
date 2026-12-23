#pragma once

#include "Entity.h"
#include "GlmConfig.h"

class ECSWorld;

namespace gts::rendering
{
    void setVisualTint(ECSWorld& world, Entity entity, const glm::vec4& tint);
}
