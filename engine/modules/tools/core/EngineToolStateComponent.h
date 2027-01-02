#pragma once

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include "Entity.h"

namespace gts::tools
{
    enum class EngineToolSelectionSource
    {
        None,
        WorldPick,
        Hierarchy
    };

    struct EngineToolStateComponent
    {
        bool                      visible = false;
        Entity                    selectedEntity{std::numeric_limits<EntityId>::max()};
        std::vector<Entity>       selection;
        Entity                    extendPick{INVALID_ENTITY};
        Entity                    editingRoot{INVALID_ENTITY};
        Entity                    gridSelection{INVALID_ENTITY};
        Entity                    pickedPlacementChild{INVALID_ENTITY};
        Entity                    hoveredEntity{std::numeric_limits<EntityId>::max()};
        EngineToolSelectionSource selectionSource = EngineToolSelectionSource::None;
        std::string               status;
    };
} // namespace gts::tools
