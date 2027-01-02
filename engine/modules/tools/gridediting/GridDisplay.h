#pragma once
#include "ViewportEditing.h"
#include "Entity.h"
#include <map>
class ECSWorld;

namespace gts::tools
{
    struct GridDisplay
    {
        std::map<float, Entity> batches;
        void                    clear(ECSWorld& world);
        void                    draw(ECSWorld& world, const GridOverlay& overlay, const glm::mat4& frame);
    };
} // namespace gts::tools
