#pragma once

#include <array>
#include <string>

#include "ToolPaneBase.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    class MenuBarPane final : public ToolPaneBase
    {
        public:
        MenuBarPane();

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&,
                    const UiLayoutSpec& layout,
                    bool                visible) override;

        void onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        gts::ui::UiLabelWidget title;
        gts::ui::UiLabelWidget menuItems;
    };

    class WorkspaceTabsPane final : public ToolPaneBase
    {
        public:
        WorkspaceTabsPane();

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
        ToolToolbarRow<3> tabs;
    };

    class ToolToolbarPane final : public ToolPaneBase
    {
        public:
        ToolToolbarPane();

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
        gts::ui::UiPanelWidget sceneGroup;
        gts::ui::UiLabelWidget viewportLabel;
        gts::ui::UiLabelWidget sceneLabel;
        gts::ui::UiPanelWidget actionGroup;
        ToolToolbarRow<4>      actions;
        gts::ui::UiPanelWidget workspaceGroup;
        gts::ui::UiLabelWidget workspaceLabel;

        static std::string workspaceLabelText(ToolWorkspace workspace);
    };

    class StatusBarPane final : public ToolPaneBase
    {
        public:
        StatusBarPane();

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
        gts::ui::UiLabelWidget status;
    };

} // namespace gts::tools
