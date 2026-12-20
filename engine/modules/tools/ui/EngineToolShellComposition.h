#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "ToolDockLayout.h"
#include "ToolWorkspaceLayout.h"
#include "UiComposition.h"
#include "UiWidget.h"

namespace gts::tools
{
    class EngineToolShellComposition : public UiComposition
    {
        public:
        explicit EngineToolShellComposition(BitmapFont& inFont);

        void setView(ToolShellView inView);

        std::vector<ToolCommand> consumeCommands();

        UiHandle particlePreviewImageHandle() const;

        UiHandle assetPreviewImageHandle() const;

        void build(UiCompositionContext& context) override;

        void update(UiCompositionContext& context) override;

        void onEvent(UiCompositionContext& context, UiEvent& event) override;

        void destroy(UiCompositionContext& context) override;

        private:
        BitmapFont&                            font;
        ToolShellView                          view;
        ToolCommandQueue                       commands;
        std::vector<std::unique_ptr<ToolPane>> panes;
        std::vector<ResolvedPaneLayout>        resolvedLayouts;

        gts::ui::UiPanelWidget topChrome;
        gts::ui::UiPanelWidget toolbarChrome;
        gts::ui::UiPanelWidget statusChrome;

        void resolvePaneLayouts();

        const ResolvedPaneLayout* resolvedLayoutFor(ToolPaneId id) const;

        static void buildChromePanel(gts::ui::UiPanelWidget&   panel,
                                     gts::ui::UiWidgetContext& context,
                                     UiHandle                  parent,
                                     const UiLayoutSpec&       layout,
                                     UiColor                   color);
    };
} // namespace gts::tools
