#pragma once

#include <array>
#include "ToolPane.h"
#include "UiCheckboxWidget.h"
#include "UiDisclosureButtonWidget.h"

namespace gts::tools
{
    class OverlayMenu
    {
        public:
        void build(gts::ui::UiWidgetContext& context, UiHandle parent, gts::ui::UiButtonDesc desc);
        void update(gts::ui::UiWidgetContext& context, bool visible, debugdraw::WorldOverlays values);
        bool onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands, BitmapFont* font);
        void destroy(gts::ui::UiWidgetContext& context);

        private:
        void close(gts::ui::UiWidgetContext& context);

        gts::ui::UiDisclosureButtonWidget                              trigger;
        std::array<gts::ui::UiCheckboxWidget, debugdraw::OverlayCount> rows;
        UiModalId                                                      modal   = UI_INVALID_MODAL;
        UiHandle                                                       overlay = UI_INVALID_HANDLE;
        UiHandle                                                       panel   = UI_INVALID_HANDLE;
    };
} // namespace gts::tools
