#pragma once

#include <algorithm>
#include <vector>

#include "EngineToolUiHelpers.h"
#include "ToolPane.h"

namespace gts::tools
{
    struct ToolDockLayoutBounds
    {
        float menuBarHeight   = 0.0f;
        float toolbarHeight   = 0.0f;
        float leftWidth       = 0.0f;
        float rightWidth      = 0.0f;
        float bottomHeight    = 0.0f;
        float statusBarHeight = 0.0f;
        float centerX         = 0.0f;
        float centerY         = 0.0f;
        float centerWidth     = 1.0f;
        float centerHeight    = 1.0f;
    };

    struct ResolvedPaneLayout
    {
        ToolPaneId   id       = ToolPaneId::WorldViewport;
        bool         visible  = false;
        ToolDockArea dockArea = ToolDockArea::Center;
        UiLayoutSpec layout   = gts::ui::fillLayout();
        int          order    = 0;
    };

    ToolDockLayoutBounds toolDockLayoutBoundsFromView(const ToolShellView& view);

    std::vector<ResolvedPaneLayout> resolveToolPaneLayouts(const std::vector<PaneDescriptor>& descriptors,
                                                           ToolWorkspace                      workspace,
                                                           const ToolDockLayoutBounds&        bounds);
} // namespace gts::tools
