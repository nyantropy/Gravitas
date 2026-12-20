#pragma once

#include <array>
#include <string>

#include "ToolPaneBase.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    class WorldViewportPane final : public ToolPaneBase
    {
        public:
        WorldViewportPane();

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
        gts::ui::UiPanelWidget topBar;
        gts::ui::UiPanelWidget bottomBar;
        gts::ui::UiLabelWidget title;
        gts::ui::UiLabelWidget scene;
        gts::ui::UiLabelWidget mode;
        gts::ui::UiLabelWidget viewMode;
        gts::ui::UiLabelWidget cameraMode;
        gts::ui::UiPanelWidget evalChip;
        gts::ui::UiPanelWidget debugChip;
        gts::ui::UiLabelWidget evalLabel;
        gts::ui::UiLabelWidget debugLabel;
    };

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
