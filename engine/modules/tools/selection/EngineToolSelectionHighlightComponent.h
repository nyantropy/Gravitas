#pragma once

#include <cstdint>
#include <limits>

#include "Entity.h"

namespace gts::tools
{
    struct EngineToolSelectionHighlightComponent
    {
        Entity   highlightEntity{std::numeric_limits<EntityId>::max()};
        Entity   targetEntity{std::numeric_limits<EntityId>::max()};
        uint64_t geometryVersion = 0;
    };
} // namespace gts::tools
