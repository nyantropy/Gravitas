#include "UiPanelSkin.h"

const UiPanelSkin& resolvePanelSkin(const UiPanelStateSkin& skin, const UiStateFlags& state)
{
    if (!state.enabled && skin.disabled.has_value())
        return *skin.disabled;

    if (state.pressed && skin.pressed.has_value())
        return *skin.pressed;

    if (state.hovered && skin.hover.has_value())
        return *skin.hover;

    return skin.normal;
}
