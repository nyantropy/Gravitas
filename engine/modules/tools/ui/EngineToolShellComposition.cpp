#include "EngineToolShellComposition.h"
#include <memory>
#include <utility>
#include <vector>
#include "ToolDockLayout.h"
#include "EngineToolPanes.h"
#include "EngineToolUiHelpers.h"
#include "ToolTheme.h"
#include "ToolWorkspaceLayout.h"
#include "UiComposition.h"
#include "UiWidget.h"

namespace gts::tools
{
    EngineToolShellComposition::EngineToolShellComposition(BitmapFont& inFont) : font(inFont)
    {
        panes.emplace_back(std::make_unique<MenuBarPane>());
        panes.emplace_back(std::make_unique<WorkspaceTabsPane>());
        panes.emplace_back(std::make_unique<ToolToolbarPane>());
        panes.emplace_back(std::make_unique<WorldViewportPane>());
        panes.emplace_back(std::make_unique<SceneBrowserPane>());
        panes.emplace_back(std::make_unique<AssetBrowserPane>());
        panes.emplace_back(std::make_unique<AssetPreviewPane>());
        panes.emplace_back(std::make_unique<EffectHierarchyPane>());
        panes.emplace_back(std::make_unique<EmitterDetailsPane>());
        panes.emplace_back(std::make_unique<ParticlePreviewViewportPane>());
        panes.emplace_back(std::make_unique<PropertyInspectorPane>());
        panes.emplace_back(std::make_unique<DiagnosticsPane>());
        panes.emplace_back(std::make_unique<StatusBarPane>());
    }

    void EngineToolShellComposition::setView(ToolShellView inView)
    {
        view = std::move(inView);
    }

    std::vector<ToolCommand> EngineToolShellComposition::consumeCommands()
    {
        return commands.consume();
    }

    UiHandle EngineToolShellComposition::particlePreviewImageHandle() const
    {
        for (const auto& pane : panes)
        {
            const UiHandle previewHandle = pane->previewImageHandle();
            if (previewHandle != UI_INVALID_HANDLE)
                return previewHandle;
        }
        return UI_INVALID_HANDLE;
    }

    UiHandle EngineToolShellComposition::assetPreviewImageHandle() const
    {
        for (const auto& pane : panes)
        {
            const UiHandle previewHandle = pane->assetPreviewImageHandle();
            if (previewHandle != UI_INVALID_HANDLE)
                return previewHandle;
        }
        return UI_INVALID_HANDLE;
    }

    void EngineToolShellComposition::build(UiCompositionContext& context)
    {
        gts::ui::UiWidgetContext widgetContext(context);
        context.ui.setLayout(context.surface, context.root, gts::ui::fillLayout());
        context.ui.setState(context.surface, context.root, toolui::visibleState(true, true, false));

        buildChromePanel(topChrome,
                         widgetContext,
                         context.root,
                         toolui::rect(0.0f, 0.0f, 1.0f, view.topBarHeight),
                         ToolTheme::barBackground);
        buildChromePanel(toolbarChrome,
                         widgetContext,
                         context.root,
                         toolui::rect(0.0f, view.topBarHeight, 1.0f, view.viewportToolbarHeight),
                         ToolTheme::viewportBar);
        buildChromePanel(statusChrome,
                         widgetContext,
                         context.root,
                         toolui::rect(0.0f, 1.0f - view.bottomBarHeight, 1.0f, view.bottomBarHeight),
                         ToolTheme::barBackground);
        resolvePaneLayouts();
        for (auto& pane : panes)
        {
            const ResolvedPaneLayout* resolved = resolvedLayoutFor(pane->descriptor().id);
            pane->build(
                widgetContext, context.root, &font, resolved == nullptr ? gts::ui::fillLayout() : resolved->layout);
        }
    }

    void EngineToolShellComposition::update(UiCompositionContext& context)
    {
        gts::ui::UiWidgetContext widgetContext(context);
        context.ui.setState(context.surface, context.root, toolui::visibleState(true, true, false));

        widgetContext.ui.setLayout(
            widgetContext.surface, topChrome.root(), toolui::rect(0.0f, 0.0f, 1.0f, view.topBarHeight));
        widgetContext.ui.setLayout(widgetContext.surface,
                                   toolbarChrome.root(),
                                   toolui::rect(0.0f, view.topBarHeight, 1.0f, view.viewportToolbarHeight));
        widgetContext.ui.setLayout(widgetContext.surface,
                                   statusChrome.root(),
                                   toolui::rect(0.0f, 1.0f - view.bottomBarHeight, 1.0f, view.bottomBarHeight));
        topChrome.setVisible(widgetContext, true);
        toolbarChrome.setVisible(widgetContext, true);
        statusChrome.setVisible(widgetContext, true);
        resolvePaneLayouts();
        for (auto& pane : panes)
        {
            const ResolvedPaneLayout* resolved = resolvedLayoutFor(pane->descriptor().id);
            pane->update(widgetContext,
                         view,
                         resolved == nullptr ? gts::ui::fillLayout() : resolved->layout,
                         resolved != nullptr && resolved->visible);
        }
    }

    void EngineToolShellComposition::onEvent(UiCompositionContext& context, UiEvent& event)
    {
        gts::ui::UiWidgetContext widgetContext(context);
        for (auto& pane : panes)
        {
            const ResolvedPaneLayout* resolved = resolvedLayoutFor(pane->descriptor().id);
            if (resolved != nullptr && resolved->visible)
                pane->onEvent(widgetContext, event, commands, view);
        }
    }

    void EngineToolShellComposition::destroy(UiCompositionContext& context)
    {
        gts::ui::UiWidgetContext widgetContext(context);
        for (auto& pane : panes)
            pane->destroy(widgetContext);

        statusChrome.destroy(widgetContext);
        toolbarChrome.destroy(widgetContext);
        topChrome.destroy(widgetContext);
    }

    void EngineToolShellComposition::resolvePaneLayouts()
    {

        std::vector<PaneDescriptor> descriptors;
        descriptors.reserve(panes.size());
        for (const auto& pane : panes)
            descriptors.push_back(pane->descriptor());

        descriptors     = applyToolWorkspacePaneRoles(descriptors, view.activeWorkspace);
        resolvedLayouts = resolveToolPaneLayouts(descriptors, view.activeWorkspace, toolDockLayoutBoundsFromView(view));
    }

    const ResolvedPaneLayout* EngineToolShellComposition::resolvedLayoutFor(ToolPaneId id) const
    {
        for (const ResolvedPaneLayout& layout : resolvedLayouts)
        {
            if (layout.id == id)
                return &layout;
        }
        return nullptr;
    }

    void EngineToolShellComposition::buildChromePanel(gts::ui::UiPanelWidget&   panel,
                                                      gts::ui::UiWidgetContext& context,
                                                      UiHandle                  parent,
                                                      const UiLayoutSpec&       layout,
                                                      UiColor                   color)
    {
        gts::ui::UiPanelDesc desc;
        desc.layout = layout;
        desc.styleClass.clear();
        desc.enabled      = true;
        desc.interactable = true;
        panel.build(context, parent, desc);
        toolui::setPanelPayload(context.ui,
                                context.surface,
                                panel.root(),
                                color,
                                ToolTheme::borderSubtle,
                                ToolTheme::panelBorderWidth,
                                {0.0f, 0.0f, 0.0f, 0.0f},
                                {},
                                0.0f);
    }
} // namespace gts::tools
