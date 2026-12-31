#pragma once

#include <cstddef>

#include "ObjectMenu.h"
#include "ToolCommandDialog.h"
#include "ToolPaneBase.h"
#include "UiDropdownWidget.h"

namespace gts::tools
{
    class ObjectBrowserPane final : public ToolPaneBase
    {
        public:
        ObjectBrowserPane();

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;

        void onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     const ToolShellView&      view) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        UiHandle                  document = UI_INVALID_HANDLE;
        gts::ui::UiButtonWidget   frame;
        ToolSearchField           search;
        gts::ui::UiDropdownWidget nodeActions;
        gts::ui::UiButtonWidget   extract;
        ToolCommandDialog         dialog;
        ObjectMenu                menu;
        ToolListSection           list;
        UiHandle                  pager = UI_INVALID_HANDLE;
        ToolToolbarRow            pageButtons;
        gts::ui::UiLabelWidget    page;
        gts::ui::UiLabelWidget    scope;
        gts::ui::UiButtonWidget   save;
    };

} // namespace gts::tools
