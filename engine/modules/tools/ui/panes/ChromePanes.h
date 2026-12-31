#pragma once

#include <array>
#include <string>

#include "OverlayMenu.h"
#include "UiDropdownWidget.h"
#include "ToolCommandDialog.h"
#include "ToolPaneBase.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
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
        struct WorkspaceTab
        {
            ToolWorkspace              workspace;
            const char*                title;
            gts::ui::UiButtonWidget    button{};
            gts::ui::UiSeparatorWidget indicator{};
        };

        gts::ui::UiStackWidget      strip;
        gts::ui::UiLabelWidget      title;
        std::array<WorkspaceTab, 3> tabs{{{ToolWorkspace::World, "World"},
                                          {ToolWorkspace::Assets, "Assets"},
                                          {ToolWorkspace::Dialogue, "Dialogue"}}};
    };

    class DocumentTabsPane final : public ToolPaneBase
    {
        public:
        explicit DocumentTabsPane(ToolCommandQueue& commands);
        void build(gts::ui::UiWidgetContext&, UiHandle, BitmapFont*, const UiLayoutSpec&) override;
        void update(gts::ui::UiWidgetContext&, const ToolShellView&, const UiLayoutSpec&, bool) override;
        void onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) override;
        void destroy(gts::ui::UiWidgetContext&) override;

        private:
        void              activate(gts::ui::UiWidgetContext&, const ToolShellView&, ToolCommandType);
        void              focus(const ToolSelectableRowData&);
        ToolCommandQueue& queue;
        ToolToolbarRow    buttons;
        ToolCommandDialog dialog;
        size_t            first = 0;
        std::string       current;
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
        gts::ui::UiStackWidget    sceneGroup;
        gts::ui::UiLabelWidget    sceneCaption;
        gts::ui::UiLabelWidget    sceneLabel;
        gts::ui::UiDropdownWidget scenes;
        gts::ui::UiLabelWidget    workspaceInfo;
        gts::ui::UiPanelWidget    actionGroup;
        gts::ui::UiButtonWidget   reloadScene;
        gts::ui::UiButtonWidget   viewport;
        ToolCommandDialog         confirmReload;
        ToolToolbarRow            actions;
        ToolToolbarRow            worldActions;
        gts::ui::UiButtonWidget   place;
        gts::ui::UiButtonWidget   editPrefab;
        OverlayMenu               overlays;
        gts::ui::UiButtonWidget   colliderGuides;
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
        gts::ui::UiLabelWidget particleInfo;
    };

} // namespace gts::tools
