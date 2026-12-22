#pragma once

#include <cstddef>

#include "ToolPaneBase.h"
#include "ToolPropertyInspector.h"

namespace gts::tools
{
    class SceneBrowserPane final : public ToolPaneBase
    {
        public:
        SceneBrowserPane();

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
        ToolToolbarRow             tabs;
        ToolSearchField            search;
        UiHandle                   listPanel = UI_INVALID_HANDLE;
        ToolListSection            list;
        UiHandle                   detailPanel   = UI_INVALID_HANDLE;
        UiHandle                   attachmentRow = UI_INVALID_HANDLE;
        gts::ui::UiTextFieldWidget attachmentName;
        ToolPropertyInspector      inspector;
        UiHandle                   pager = UI_INVALID_HANDLE;
        ToolToolbarRow             pageButtons;
        gts::ui::UiLabelWidget     page;
        UiHandle                   prefab = UI_INVALID_HANDLE;
        gts::ui::UiLabelWidget     prefabLabel;
        gts::ui::UiButtonWidget    newPrefab;
        gts::ui::UiTextFieldWidget name;
        ToolToolbarRow             actions;
    };

} // namespace gts::tools
