#pragma once

#include <vector>
#include "ToolPaneBase.h"

namespace gts::tools
{
    class AssetDrawerPane final : public ToolPaneBase
    {
        public:
        AssetDrawerPane();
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
        struct Tile
        {
            gts::ui::UiButtonWidget button;
            gts::ui::UiImageWidget  image;
            gts::ui::UiLabelWidget  caption;
        };
        gts::ui::UiButtonWidget toggle;
        UiHandle                body = UI_INVALID_HANDLE;
        ToolSearchField         search;
        gts::ui::UiLabelWidget  hint;
        gts::ui::UiButtonWidget previous;
        gts::ui::UiButtonWidget next;
        std::vector<Tile>       tiles;
        size_t                  page = 0;
        std::string             filter;
    };
} // namespace gts::tools
