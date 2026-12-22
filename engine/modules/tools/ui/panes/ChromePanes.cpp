#include "ChromePanes.h"
#include <array>
#include <string>
#include "ToolPaneBase.h"
#include "ToolStringUtils.h"

namespace gts::tools
{
    WorkspaceTabsPane::WorkspaceTabsPane()
        : ToolPaneBase({ToolPaneId::WorkspaceTabs, ToolDockArea::MenuBar, "Workspaces", true, true, 0})
    {
    }

    void WorkspaceTabsPane::build(gts::ui::UiWidgetContext& context,
                                  UiHandle                  parent,
                                  BitmapFont*               font,
                                  const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, transparent(), false);
        gts::ui::UiStackDesc stack;
        stack.layout = gts::ui::fillLayout();
        stack.axis   = UiLayoutAxis::Horizontal;
        strip.build(context, content(), stack);

        auto item                       = gts::ui::fillLayout();
        item.constraints.preferredWidth = {UiLayoutUnit::Pixels, 120.0f};
        title.build(context,
                    strip.root(),
                    label("GRAVITAS", item, ToolTheme::focus, ToolTheme::titleTextScale, UiHorizontalAlign::Center));

        item.constraints.preferredWidth = {UiLayoutUnit::Pixels, 108.0f};
        gts::ui::UiSeparatorDesc indicator;
        indicator.layout                             = gts::ui::fillLayout();
        indicator.layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 3.0f};
        indicator.styleClass.clear();

        int tabIndex = 0;
        for (auto& tab : tabs)
        {
            auto desc           = button(tab.title, item, ToolTheme::buttonTextScale);
            desc.semanticRole   = UiSemanticRole::Tab;
            desc.navigationRole = UiNavigationRole::Tab;
            desc.tabIndex       = tabIndex++;
            tab.button.build(context, strip.root(), desc);
            tab.indicator.build(context, tab.button.root(), indicator);
            toolui::setRectPayload(context.ui, context.surface, tab.indicator.root(), ToolTheme::accent);
        }
    }

    void WorkspaceTabsPane::update(gts::ui::UiWidgetContext& context,
                                   const ToolShellView&      view,
                                   const UiLayoutSpec&       layout,
                                   bool                      visible)
    {
        updateRoot(context, layout, visible);
        for (auto& tab : tabs)
        {
            const bool selected = tab.workspace == view.activeWorkspace;
            syncToolButton(context, tab.button, visible, tab.title, true, selected, ToolButtonStyle::Tab);
            tab.indicator.setVisible(context, visible && selected);
        }
    }

    void WorkspaceTabsPane::onEvent(gts::ui::UiWidgetContext& context,
                                    UiEvent&                  event,
                                    ToolCommandQueue&         commands,
                                    const ToolShellView&      view)
    {
        for (auto& tab : tabs)
        {
            tab.button.onEvent(context, event);
            if (tab.button.consumePressed() && tab.workspace != view.activeWorkspace)
                commands.push({ToolCommandType::SetWorkspace, tab.workspace});
        }
    }

    void WorkspaceTabsPane::destroy(gts::ui::UiWidgetContext& context)
    {
        for (auto& tab : tabs)
        {
            tab.indicator.destroy(context);
            tab.button.destroy(context);
        }
        title.destroy(context);
        strip.destroy(context);
        destroyRoot(context);
    }

    ToolToolbarPane::ToolToolbarPane()
        : ToolPaneBase({ToolPaneId::ToolToolbar, ToolDockArea::Toolbar, "Toolbar", true, true, 0})
    {
    }

    void ToolToolbarPane::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, transparent(), false);
        gts::ui::UiStackDesc stack;
        stack.layout = toolui::rect(0, 0, 0.40f, 1);
        stack.axis   = UiLayoutAxis::Horizontal;
        sceneGroup.build(context, content(), stack);
        auto captionLayout                       = gts::ui::fillLayout();
        captionLayout.constraints.preferredWidth = {UiLayoutUnit::Pixels, 74.0f};
        sceneCaption.build(
            context,
            sceneGroup.root(),
            label("Scene", captionLayout, ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Center));
        auto nameLayout             = gts::ui::fillLayout();
        nameLayout.constraints.grow = 1.0f;
        sceneLabel.build(context, sceneGroup.root(), label("", nameLayout, ToolTheme::text, ToolTheme::bodyTextScale));

        buildPanel(
            context, actionGroup, content(), toolui::rect(0.40f, 0.0f, 0.40f, 1.0f), transparent(), false, false);
        std::array<ToolToolbarButtonSlot, 4> slots;
        slots[0] = {"Save", toolui::rect(0.025f, 0.150f, 0.170f, 0.700f)};
        slots[1] = {"Reload", toolui::rect(0.215f, 0.150f, 0.210f, 0.700f)};
        slots[2] = {"Play", toolui::rect(0.445f, 0.150f, 0.170f, 0.700f)};
        slots[3] = {"Restart", toolui::rect(0.635f, 0.150f, 0.340f, 0.700f)};
        actions.build(context, actionGroup.content(), font, slots, ToolTheme::buttonTextScale);
        auto guidesLayout                            = toolui::rect(0.82f, 0.15f, 0.165f, 0.70f);
        guidesLayout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 144.0f};
        guidesLayout.constraints.horizontalAlignment = UiLayoutAlignment::End;
        cameraGuides.build(context, content(), button("", guidesLayout, ToolTheme::buttonTextScale));
    }

    void ToolToolbarPane::update(gts::ui::UiWidgetContext& context,
                                 const ToolShellView&      view,
                                 const UiLayoutSpec&       layout,
                                 bool                      visible)
    {
        updateRoot(context, layout, visible);
        const std::string activeScene =
            view.activeSceneName.empty() ? "none" : toolui::compact(view.activeSceneName, 48);
        sceneLabel.setText(context, activeScene);
        const bool particleWorkspace = view.activeWorkspace == ToolWorkspace::Particles;
        sceneGroup.setVisible(context, visible);
        actionGroup.setVisible(context, visible && particleWorkspace);
        sceneCaption.setVisible(context, visible);
        sceneLabel.setVisible(context, visible);
        actions.sync(context, 0, visible && particleWorkspace, "Save", view.particleLoaded, false);
        actions.sync(context, 1, visible && particleWorkspace, "Reload", view.particleLoaded, false);
        actions.sync(context,
                     2,
                     visible && particleWorkspace,
                     view.particlePlaying ? "Pause" : "Play",
                     view.particleLoaded,
                     false);
        actions.sync(context, 3, visible && particleWorkspace, "Restart", view.particleLoaded, false);
        syncToolButton(context,
                       cameraGuides,
                       visible && view.cameraGuidesAvailable,
                       view.cameraGuidesVisible ? "Hide cameras" : "Show cameras",
                       true,
                       view.cameraGuidesVisible);
    }

    void ToolToolbarPane::onEvent(gts::ui::UiWidgetContext& context,
                                  UiEvent&                  event,
                                  ToolCommandQueue&         commands,
                                  const ToolShellView&)
    {
        cameraGuides.onEvent(context, event);
        if (cameraGuides.consumePressed())
            commands.push({ToolCommandType::ToggleCameraGuides});

        actions.onEvent(context, event);

        if (actions.consumePressed(0))
            commands.push({ToolCommandType::SaveParticleEffect});
        if (actions.consumePressed(1))
            commands.push({ToolCommandType::ReloadParticleEffect});
        if (actions.consumePressed(2))
            commands.push({ToolCommandType::ToggleParticlePlayback});
        if (actions.consumePressed(3))
            commands.push({ToolCommandType::RestartParticlePreview});
    }

    void ToolToolbarPane::destroy(gts::ui::UiWidgetContext& context)
    {
        sceneCaption.destroy(context);
        sceneLabel.destroy(context);
        actions.destroy(context);
        cameraGuides.destroy(context);
        actionGroup.destroy(context);
        sceneGroup.destroy(context);
        destroyRoot(context);
    }

    StatusBarPane::StatusBarPane()
        : ToolPaneBase({ToolPaneId::StatusBar, ToolDockArea::StatusBar, "Status", true, true, 0})
    {
    }

    void StatusBarPane::build(gts::ui::UiWidgetContext& context,
                              UiHandle                  parent,
                              BitmapFont*               font,
                              const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, transparent(), false);
        status.build(
            context,
            content(),
            label("", toolui::rect(0.014f, 0.120f, 0.960f, 0.760f), ToolTheme::statusText, ToolTheme::smallTextScale));
    }

    void StatusBarPane::update(gts::ui::UiWidgetContext& context,
                               const ToolShellView&      view,
                               const UiLayoutSpec&       layout,
                               bool                      visible)
    {
        updateRoot(context, layout, visible);
        status.setText(context, view.status);
    }

    void StatusBarPane::onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) {}

    void StatusBarPane::destroy(gts::ui::UiWidgetContext& context)
    {
        status.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
