#pragma once

#include <vector>
#include "DebugDrawSettingsComponent.h"
#include "Entity.h"
#include "UiTypes.h"

struct EcsControllerContext;
namespace gts::tools
{
    struct WorldMarker
    {
        UiRect                  rect;
        debugdraw::WorldOverlay category;
        bool                    selected;
        bool                    hovered;
    };

    std::vector<WorldMarker>
    projectWorldMarkers(const EcsControllerContext& ctx, debugdraw::WorldOverlays overlays, Entity selected);
} // namespace gts::tools
