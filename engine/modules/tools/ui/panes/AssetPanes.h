#pragma once

#include "ToolPaneBase.h"
#include <array>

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
        std::array<gts::ui::UiButtonWidget, 3> kinds;
        ToolSearchField                        search;
        ToolListSection                        assets;
    };
} // namespace gts::tools
