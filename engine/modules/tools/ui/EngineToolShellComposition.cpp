#include "EngineToolShellComposition.h"
#include <memory>
#include <utility>
#include <vector>
#include "ToolDockLayout.h"
#include "EngineToolPanes.h"
#include "panes/DialoguePane.h"
#include "EngineToolUiHelpers.h"
#include "ToolTheme.h"
#include "ToolWorkspaceLayout.h"
#include "UiComposition.h"
#include "UiWidget.h"

namespace gts::tools
{
    EngineToolShellComposition::EngineToolShellComposition(BitmapFont& inFont, DialogueEditorSession& dialogue)
        : font(inFont)
    {
        panes.emplace_back(std::make_unique<WorkspaceTabsPane>());
        panes.emplace_back(std::make_unique<DocumentTabsPane>(commands));
        panes.emplace_back(std::make_unique<ToolToolbarPane>());
        panes.emplace_back(std::make_unique<SceneBrowserPane>());
        panes.emplace_back(std::make_unique<AssetBrowserPane>());
        panes.emplace_back(std::make_unique<EffectHierarchyPane>());
        panes.emplace_back(std::make_unique<PreviewPane>());
        panes.emplace_back(std::make_unique<PropertyInspectorPane>());
        panes.emplace_back(std::make_unique<StatusBarPane>());
        panes.emplace_back(std::make_unique<DialoguePane>(dialogue));
    }

    void EngineToolShellComposition::setView(ToolShellView inView)
    {
        view = std::move(inView);
    }

    std::vector<ToolCommand> EngineToolShellComposition::consumeCommands()
    {
        return commands.consume();
    }

    void EngineToolShellComposition::build(UiCompositionContext& context)
    {
        gts::ui::UiWidgetContext widgetContext(context);
        context.ui.setLayout(context.surface, context.root, gts::ui::fillLayout());
        context.ui.setState(context.surface, context.root, toolui::visibleState(true, true, false));

        markerLayer = context.ui.createNode(context.surface, UiNodeType::Container, context.root);
        gts::ui::setWidgetState(widgetContext, markerLayer, true, true, false);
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
        context.ui.setLayout(context.surface,
                             markerLayer,
                             toolui::rect(view.viewportX, view.viewportY, view.viewportWidth, view.viewportHeight));
        while (markers.size() < view.markers.size())
        {
            auto& marker = markers.emplace_back();
            marker.panel = context.ui.createNode(context.surface, UiNodeType::Rect, markerLayer);
            gts::ui::setWidgetState(widgetContext, marker.panel, true, true, false);
            marker.icon.build(widgetContext, marker.panel, toolui::rect(.125f, .125f, .75f, .75f));
        }
        while (markers.size() > view.markers.size())
        {
            context.ui.removeNode(context.surface, markers.back().panel);
            markers.pop_back();
        }
        for (size_t i = 0; i < markers.size(); ++i)
        {
            const auto& marker = view.markers[i];
            auto&       widget = markers[i];
            const auto& rect   = marker.rect;
            context.ui.setLayout(context.surface, widget.panel, toolui::rect(rect.x, rect.y, rect.width, rect.height));
            const bool light = marker.category == debugdraw::Lights;
            const auto tint  = light ? ToolTheme::curveYellow : ToolTheme::curveViolet;
            toolui::setPanelPayload(context.ui,
                                    context.surface,
                                    widget.panel,
                                    {0.06f, 0.09f, 0.13f, 0.92f},
                                    marker.selected  ? ToolTheme::text
                                    : marker.hovered ? tint
                                                     : UiColor{0, 0, 0, 0},
                                    marker.selected || marker.hovered ? 2.f : 0.f,
                                    {},
                                    {},
                                    14.f);
            widget.icon.sync(widgetContext, light ? "objects/light" : "objects/effect", tint);
        }
        topChrome.setVisible(widgetContext, true);
        toolbarChrome.setVisible(widgetContext, true);
        statusChrome.setVisible(widgetContext, view.bottomBarHeight > 0.0f);
        if (view.shortcut &&
            (*view.shortcut == ToolCommandType::Undo || *view.shortcut == ToolCommandType::Redo ||
             *view.shortcut == ToolCommandType::SaveAsset || *view.shortcut == ToolCommandType::SaveDocument ||
             *view.shortcut == ToolCommandType::SaveParticleEffect))
            commands.push(*view.shortcut);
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

        context.ui.removeNode(context.surface, markerLayer);
        markers.clear();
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

        for (auto& pane : descriptors)
            if (pane.id == ToolPaneId::AssetBrowser)
                pane.preferredSize = !view.projectOpen                                               ? .058f
                                     : view.activeWorkspace == ToolWorkspace::World || view.isolated ? .42f
                                     : view.editingEffect                                            ? .62f
                                                                                                     : 1.f;
        if (view.isolated)
            for (auto& pane : descriptors)
                if (pane.id == ToolPaneId::SceneBrowser)
                    pane.visibleInAssets = true;
        if (view.editingEffect)
            for (auto& pane : descriptors)
            {
                pane.visibleInAssets       = pane.visibleInParticles;
                pane.preferredSizeInAssets = pane.preferredSizeInParticles;
            }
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
        toolui::setRectPayload(context.ui, context.surface, panel.root(), color);
    }
} // namespace gts::tools
