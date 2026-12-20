#pragma once

#include <variant>

#include "UiNode.h"
#include "UiSystem.h"
#include "UiWidget.h"
#include "ToolTheme.h"

namespace gts::tools::toolui
{
    UiLayoutSpec rect(float x, float y, float w, float h);

    UiStateFlags visibleState(bool visible, bool enabled, bool interactable);

    void setRectPayload(UiSystem& ui, UiSurfaceId surface, UiHandle handle, UiColor color);

    void setPanelPayload(UiSystem&   ui,
                         UiSurfaceId surface,
                         UiHandle    handle,
                         UiColor     fill,
                         UiColor     border,
                         float       borderThickness,
                         UiColor     shadow       = {0.0f, 0.0f, 0.0f, 0.0f},
                         UiVec2      shadowOffset = {},
                         float       cornerRadius = 0.0f,
                         float       shadowBlur   = 0.0f);

    enum class SurfaceRole
    {
        Pane,
        Raised,
        Inset,
        ToolbarGroup,
        Overlay,
        Control,
        ActiveControl,
        SelectedRow,
        SectionHeader,
        Chrome
    };

    struct SurfaceStyle
    {
        UiColor fill            = ToolTheme::paneSurface;
        UiColor border          = ToolTheme::borderSubtle;
        UiColor shadow          = {0.0f, 0.0f, 0.0f, 0.0f};
        UiVec2  shadowOffset    = {};
        float   borderThickness = ToolTheme::panelBorderWidth;
        float   cornerRadius    = ToolTheme::radiusMedium;
        float   shadowBlur      = 0.0f;
    };

    void setSurfacePayload(UiSystem& ui, UiSurfaceId surface, UiHandle handle, SurfaceRole role);

    void setTextColor(UiSystem& ui, UiSurfaceId surface, UiHandle handle, UiColor color);
} // namespace gts::tools::toolui
