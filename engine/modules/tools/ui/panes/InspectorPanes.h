#pragma once

#include <string>

#include "ToolPaneBase.h"
#include "ToolPropertyInspector.h"

namespace gts::tools
{
    class PropertyInspectorPane final : public ToolPaneBase
    {
        public:
        PropertyInspectorPane();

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
                     const ToolShellView&) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        UiHandle                   heading = UI_INVALID_HANDLE;
        gts::ui::UiLabelWidget     title;
        gts::ui::UiLabelWidget     empty;
        UiHandle                   attachmentRow = UI_INVALID_HANDLE;
        gts::ui::UiTextFieldWidget attachmentName;
        ToolPropertyInspector      inspector;
    };
} // namespace gts::tools
