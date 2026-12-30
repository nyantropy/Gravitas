#pragma once

#include <array>
#include "ToolCommandDialog.h"
#include "ToolPane.h"

namespace gts::tools
{
    class ObjectMenu
    {
        public:
        void open(gts::ui::UiWidgetContext& context, BitmapFont* font, const ToolSelectableRowData& row);
        bool onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     ToolCommandDialog&        dialog,
                     BitmapFont*               font);
        void close(gts::ui::UiWidgetContext& context);

        private:
        UiModalId                              modal   = UI_INVALID_MODAL;
        UiHandle                               overlay = UI_INVALID_HANDLE;
        Entity                                 target  = INVALID_ENTITY;
        std::string                            name;
        std::array<gts::ui::UiButtonWidget, 4> buttons;
    };
} // namespace gts::tools
