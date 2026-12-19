#pragma once

#include "UiPanelSkin.h"
#include "UiSystem.h"

namespace gts::ui
{
    struct UiPanelSkinNodeHandles
    {
        UiHandle root      = UI_INVALID_HANDLE;
        UiHandle solid     = UI_INVALID_HANDLE;
        UiHandle image     = UI_INVALID_HANDLE;
        UiHandle nineSlice = UI_INVALID_HANDLE;
        UiHandle content   = UI_INVALID_HANDLE;
    };

    class UiPanelSkinNode
    {
        public:
        static UiPanelSkinNodeHandles
        build(UiSystem& ui, UiHandle parent, const UiLayoutSpec& layout, bool interactable = false);

        static void destroy(UiSystem& ui, UiPanelSkinNodeHandles& handles);

        static void setLayout(UiSystem& ui, const UiPanelSkinNodeHandles& handles, const UiLayoutSpec& layout);

        static void setState(UiSystem& ui, const UiPanelSkinNodeHandles& handles, bool visible, bool interactable);

        static void applySkin(UiSystem& ui, const UiPanelSkinNodeHandles& handles, const UiPanelSkin& skin);

        static void applyStateSkin(UiSystem& ui, const UiPanelSkinNodeHandles& handles, const UiPanelStateSkin& skin);

        private:
        static void setNodeState(UiSystem& ui, UiHandle handle, bool visible, bool interactable);
    };
} // namespace gts::ui
