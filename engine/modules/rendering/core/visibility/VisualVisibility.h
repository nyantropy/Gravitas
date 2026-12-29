#pragma once

#include "Entity.h"

class ECSWorld;

namespace gts::rendering
{
    void setVisualVisible(ECSWorld& world, Entity entity, bool visible);
} // namespace gts::rendering
