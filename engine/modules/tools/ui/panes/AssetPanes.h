#pragma once

#include "ToolPaneBase.h"
#include "UiTextFieldWidget.h"

namespace gts::tools
{
    class AssetBrowserPane final : public ToolPaneBase
    {
        public:
        AssetBrowserPane();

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
        gts::ui::UiTextFieldWidget search;
        gts::ui::UiButtonWidget    clear;
        ToolListSection            assets;
    };
} // namespace gts::tools
