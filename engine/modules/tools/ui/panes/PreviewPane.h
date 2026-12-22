#pragma once

#include "ToolPaneBase.h"

namespace gts::tools
{
    class PreviewPane final : public ToolPaneBase
    {
        public:
        PreviewPane();

        UiHandle previewImageHandle() const override;

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;

        void onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        gts::ui::UiImageWidget previewImage;
        gts::ui::UiLabelWidget placeholder;
    };

} // namespace gts::tools
