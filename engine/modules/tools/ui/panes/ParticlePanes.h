#pragma once

#include <array>
#include "ToolCommandDialog.h"
#include "ToolPaneBase.h"

namespace gts::tools
{
    class EffectHierarchyPane final : public ToolPaneBase
    {
        public:
        EffectHierarchyPane();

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
        ToolListSection                        effects;
        ToolListSection                        emitters;
        std::array<gts::ui::UiButtonWidget, 6> actions;

        ToolCommandDialog dialog;
    };
} // namespace gts::tools
