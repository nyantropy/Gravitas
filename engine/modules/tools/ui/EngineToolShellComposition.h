#pragma once

#include <array>
#include "UiSplitterWidget.h"
#include <memory>
#include <utility>
#include <vector>

#include "ToolDockLayout.h"
#include "ToolWorkspaceLayout.h"
#include "UiComposition.h"
#include "UiWidget.h"
#include "UiIconWidget.h"

namespace gts::tools
{
    class DialogueEditorSession;

    class EngineToolShellComposition : public UiComposition
    {
        public:
        EngineToolShellComposition(BitmapFont& inFont, DialogueEditorSession& dialogue);

        void setView(ToolShellView inView);

        std::vector<ToolCommand> consumeCommands();

        void build(UiCompositionContext& context) override;

        void update(UiCompositionContext& context) override;

        void onEvent(UiCompositionContext& context, UiEvent& event) override;

        void destroy(UiCompositionContext& context) override;

        private:
        BitmapFont&                                      font;
        ToolShellView                                    view;
        std::array<gts::ui::UiSplitterWidget, DockCount> splitters;
        ToolCommandQueue                                 commands;
        std::vector<std::unique_ptr<ToolPane>>           panes;
        std::vector<ResolvedPaneLayout>                  resolvedLayouts;

        struct MarkerWidget
        {
            UiHandle              panel;
            gts::ui::UiIconWidget icon;
        };

        UiHandle                  markerLayer = UI_INVALID_HANDLE;
        std::vector<MarkerWidget> markers;
        gts::ui::UiPanelWidget    topChrome;
        gts::ui::UiPanelWidget    toolbarChrome;
        gts::ui::UiPanelWidget    statusChrome;

        void resolvePaneLayouts();

        const ResolvedPaneLayout* resolvedLayoutFor(ToolPaneId id) const;

        static void buildChromePanel(gts::ui::UiPanelWidget&   panel,
                                     gts::ui::UiWidgetContext& context,
                                     UiHandle                  parent,
                                     const UiLayoutSpec&       layout,
                                     UiColor                   color);
    };
} // namespace gts::tools
