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
        ToolPropertyInspector<5, 18> inspector;
    };

    class DiagnosticsPane final : public ToolPaneBase
    {
        public:
        DiagnosticsPane();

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
        static constexpr size_t MaxLines = 5;

        ToolInspectorSection<MaxLines> diagnostics;
    };

} // namespace gts::tools
