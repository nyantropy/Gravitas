#pragma once

#include <cstddef>

#include "ToolPaneBase.h"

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
        static constexpr size_t MaxRows = 10;

        ToolListSection<MaxRows> scenes;
    };

} // namespace gts::tools
