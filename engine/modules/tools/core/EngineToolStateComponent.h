#pragma once

#include <cstddef>
#include <limits>
#include <string>

#include "Entity.h"

namespace gts::tools
{
    enum class EngineToolSelectionSource
    {
        None,
        WorldPick
    };

    struct EngineToolStateComponent
    {
        bool                      visible = false;
        Entity                    selectedEntity{std::numeric_limits<EntityId>::max()};
        Entity                    hoveredEntity{std::numeric_limits<EntityId>::max()};
        EngineToolSelectionSource selectionSource = EngineToolSelectionSource::None;
        std::string               status          = "F6 TO HIDE";
    };
} // namespace gts::tools
