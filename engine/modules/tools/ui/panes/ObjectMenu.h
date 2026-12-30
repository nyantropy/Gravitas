#pragma once

#include <span>
#include "ToolCommandDialog.h"
#include "ToolPane.h"
#include "UiContextMenuWidget.h"

namespace gts::tools
{
    class ObjectMenu
    {
        public:
        void
        open(gts::ui::UiWidgetContext& context, BitmapFont* font, UiVec2 position, const ToolSelectableRowData& row);
        void sync(gts::ui::UiWidgetContext& context, std::span<const ToolSelectableRowData> rows);
        bool onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     ToolCommandDialog&        dialog,
                     BitmapFont*               font);
        void close(gts::ui::UiWidgetContext& context);

        private:
        gts::ui::UiContextMenuWidget popup;
        Entity                       target = INVALID_ENTITY;
        std::string                  name;
    };
} // namespace gts::tools
