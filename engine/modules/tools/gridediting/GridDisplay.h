#pragma once
#include "ViewportEditing.h"
#include "Entity.h"
class ECSWorld;

namespace gts::tools
{
    struct GridDisplay
    {
        Entity entity = INVALID_ENTITY;
        void   clear(ECSWorld& world);
        void   draw(ECSWorld& world, const GridOverlay& overlay, const glm::mat4& frame);
    };
} // namespace gts::tools
