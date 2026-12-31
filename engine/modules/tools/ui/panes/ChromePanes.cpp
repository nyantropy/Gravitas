#include "ChromePanes.h"
#include <array>
#include <algorithm>
#include <string>
#include "ToolPaneBase.h"
#include "ToolStringUtils.h"
#include "ToolWorkspaceLayout.h"

namespace gts::tools
{
    WorkspaceTabsPane::WorkspaceTabsPane()
        : ToolPaneBase({.id                = ToolPaneId::WorkspaceTabs,
                        .dockArea          = ToolDockArea::MenuBar,
                        .title             = "Workspaces",
                        .visibleInDialogue = true})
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
        item.constraints.maxWidth       = {UiLayoutUnit::SurfaceWidth, WorkspaceTabsWidth / (tabs.size() + 1)};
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

    DocumentTabsPane::DocumentTabsPane(ToolCommandQueue& commands)
        : ToolPaneBase({ToolPaneId::DocumentTabs, ToolDockArea::MenuBar, "Documents", false}), queue(commands)
    {
    }

    void DocumentTabsPane::build(gts::ui::UiWidgetContext& context,
                                 UiHandle                  parent,
                                 BitmapFont*               font,
                                 const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, transparent(), false);
        const std::array<ToolToolbarButtonSlot, 7> slots{{{"+", toolui::rect(.01f, .08f, .07f, .84f)},
                                                          {"<", toolui::rect(.09f, .08f, .06f, .84f)},
                                                          {"", toolui::rect(.16f, .08f, .26f, .84f)},
                                                          {"", toolui::rect(.43f, .08f, .26f, .84f)},
                                                          {">", toolui::rect(.70f, .08f, .06f, .84f)},
                                                          {"Save as", toolui::rect(.77f, .08f, .15f, .84f)},
                                                          {"x", toolui::rect(.93f, .08f, .06f, .84f)}}};
        buttons.build(context, content(), font, slots);
    }

    void DocumentTabsPane::focus(const ToolSelectableRowData& row)
    {
        ToolCommand command(row.secondary == "particle" ? ToolCommandType::OpenParticleEffect
                                                        : ToolCommandType::SelectAsset);
        command.value = row.id;
        queue.push(std::move(command));
    }

    void
    DocumentTabsPane::activate(gts::ui::UiWidgetContext& context, const ToolShellView& view, ToolCommandType action)
    {
        const auto& docs   = view.documents;
        const auto  active = std::ranges::find(docs, true, &ToolSelectableRowData::selected);
        if (action == ToolCommandType::SelectAsset && !docs.empty())
            focus(active == docs.end() || std::next(active) == docs.end() ? docs.front() : *std::next(active));
        else if (active != docs.end())
        {
            if (action == ToolCommandType::CloseDocument)
            {
                if (active->warning)
                    dialog.open(context,
                                font,
                                action,
                                {"Close document?",
                                 "Keep your edits to " + active->primary + "?",
                                 "",
                                 "Discard",
                                 active->secondary == "particle" ? view.particleEditable : !view.assetMissing});
                else
                    queue.push(action);
            }
            else if (action == ToolCommandType::SaveModelAs && (view.isolated || view.surfaceSelected))
            {
                ToolCommand create(ToolCommandType::RequestCreate);
                create.target.purpose = view.surfaceSelected ? CreatePurpose::CopyMaterial : CreatePurpose::CopyPrefab;
                queue.push(std::move(create));
            }
            else if (action == ToolCommandType::SaveModelAs && !view.textureSelected && !view.prefabSelected)
                dialog.open(context,
                            font,
                            action,
                            {"Save model as", "New model name in the same category", "Display name", "Save as"});
            else if (action == ToolCommandType::SaveParticleEffectAs)
                dialog.open(
                    context, font, action, {"Save effect as", "New project effect name", "Effect name", "Save as"});
        }
    }

    void DocumentTabsPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
        {
            dialog.close(context);
            return;
        }
        const auto& docs   = view.documents;
        const auto  active = std::ranges::find(docs, true, &ToolSelectableRowData::selected);
        if (active != docs.end() && current != active->id)
        {
            current = active->id;
            first   = static_cast<size_t>(active - docs.begin()) / 2 * 2;
        }
        if (first >= docs.size())
            first = 0;
        buttons.sync(context, 0, true, "+", true, false, ToolButtonStyle::Add);
        buttons.sync(context, 1, true, "<", first > 0, false);
        for (size_t i = 0; i < 2; ++i)
        {
            const auto* row = first + i < docs.size() ? &docs[first + i] : nullptr;
            buttons.sync(context,
                         2 + i,
                         row,
                         row ? (row->warning ? "* " : "") + toolui::compact(row->primary, 16) : "",
                         true,
                         row && row->selected);
        }
        buttons.sync(context, 4, true, ">", first + 2 < docs.size(), false);
        buttons.sync(
            context, 5, true, "Save as", active != docs.end() && !view.textureSelected, false, ToolButtonStyle::Add);
        buttons.sync(context, 6, true, "x", active != docs.end(), false);
        if (view.shortcut)
            activate(context, view, *view.shortcut);
        dialog.sync(context);
    }

    void DocumentTabsPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        if (dialog.onEvent(context, event, commands))
            return;
        buttons.onEvent(context, event);
        if (buttons.consumePressed(0))
            queue.push(ToolCommandType::RequestCreate);
        if (buttons.consumePressed(1) && first >= 2)
            first -= 2;
        for (size_t i = 0; i < 2; ++i)
            if (buttons.consumePressed(2 + i) && first + i < view.documents.size())
                focus(view.documents[first + i]);
        if (buttons.consumePressed(4) && first + 2 < view.documents.size())
            first += 2;
        if (buttons.consumePressed(5))
            activate(context,
                     view,
                     view.activeWorkspace == ToolWorkspace::Assets && !view.editingEffect
                         ? ToolCommandType::SaveModelAs
                         : ToolCommandType::SaveParticleEffectAs);
        if (buttons.consumePressed(6))
            activate(context, view, ToolCommandType::CloseDocument);
    }

    void DocumentTabsPane::destroy(gts::ui::UiWidgetContext& context)
    {
        dialog.close(context);
        buttons.destroy(context);
        destroyRoot(context);
    }

    ToolToolbarPane::ToolToolbarPane()
        : ToolPaneBase({ToolPaneId::ToolToolbar, ToolDockArea::Toolbar, "Toolbar", true, true, true})
    {
    }

    void ToolToolbarPane::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, transparent(), false);
        gts::ui::UiStackDesc stack;
        stack.layout                = toolui::rect(0, 0, 0.40f, 1);
        stack.axis                  = UiLayoutAxis::Horizontal;
        stack.layout.stackGapPixels = 5;
        sceneGroup.build(context, content(), stack);
        auto captionLayout                       = gts::ui::fillLayout();
        captionLayout.constraints.preferredWidth = {UiLayoutUnit::Pixels, 56.0f};
        sceneCaption.build(
            context,
            sceneGroup.root(),
            label("Scene", captionLayout, ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Center));
        auto nameLayout             = gts::ui::fillLayout();
        nameLayout.constraints.grow = 1.0f;
        sceneLabel.build(context, sceneGroup.root(), label("", nameLayout, ToolTheme::text, ToolTheme::bodyTextScale));

        nameLayout.constraints.preferredHeight   = {UiLayoutUnit::Percent, .72f};
        nameLayout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        scenes.build(context, sceneGroup.root(), toolDropdown(font, "Choose scene", nameLayout));
        auto reloadLayout                          = toolui::rect(0, 0.15f, 1, 0.70f);
        reloadLayout.constraints.preferredWidth    = {UiLayoutUnit::Pixels, 82.0f};
        reloadLayout.constraints.preferredHeight   = {UiLayoutUnit::Percent, 0.70f};
        reloadLayout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        reloadScene.build(context, sceneGroup.root(), button("Reload", reloadLayout, ToolTheme::buttonTextScale));

        auto actionLayout                            = toolui::rect(0.40f, 0, 0.40f, 1);
        actionLayout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 400.0f};
        actionLayout.constraints.horizontalAlignment = UiLayoutAlignment::Center;
        gts::ui::UiPanelDesc actionsPanel;
        actionsPanel.layout = actionLayout;
        actionsPanel.styleClass.clear();
        actionsPanel.interactable = false;
        actionGroup.build(context, content(), actionsPanel);
        toolui::setRectPayload(context.ui, context.surface, actionGroup.root(), transparent());
        std::array<ToolToolbarButtonSlot, 4> slots;
        slots[0] = {"Save", toolui::rect(0.01f, 0.15f, 0.23f, 0.70f)};
        slots[1] = {"Reload", toolui::rect(0.26f, 0.15f, 0.23f, 0.70f)};
        slots[2] = {"Play", toolui::rect(0.51f, 0.15f, 0.23f, 0.70f)};
        slots[3] = {"Restart", toolui::rect(0.76f, 0.15f, 0.23f, 0.70f)};
        workspaceInfo.build(
            context,
            content(),
            label("", gts::ui::fillLayout(), ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Right));
        actions.build(context, actionGroup.content(), font, slots, ToolTheme::buttonTextScale);
        std::array<ToolToolbarButtonSlot, 6> worldSlots;
        for (size_t i = 0; i < worldSlots.size(); ++i)
            worldSlots[i].layout = toolui::rect(0.309f + 0.066f * static_cast<float>(i), 0.15f, 0.061f, 0.70f);
        worldActions.build(context, content(), font, worldSlots);
        viewport.build(
            context, content(), button("", toolui::rect(.711f, .15f, .102f, .7f), ToolTheme::smallTextScale));
        place.build(context,
                    content(),
                    button("Add to World", toolui::rect(0.82f, 0.15f, 0.165f, 0.70f), ToolTheme::buttonTextScale));
        editPrefab.build(context,
                         content(),
                         button("Edit in World", toolui::rect(.707f, .15f, .11f, .7f), ToolTheme::buttonTextScale));
        colliderGuides.build(context,
                             content(),
                             button("Colliders", toolui::rect(0.71f, 0.15f, 0.10f, 0.70f), ToolTheme::buttonTextScale));
        auto guidesLayout                            = toolui::rect(0.82f, 0.15f, 0.165f, 0.70f);
        guidesLayout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 144.0f};
        guidesLayout.constraints.horizontalAlignment = UiLayoutAlignment::End;
        overlays.build(
            context, content(), button("Overlays", guidesLayout, ToolTheme::buttonTextScale, UiHorizontalAlign::Left));
    }

    void ToolToolbarPane::update(gts::ui::UiWidgetContext& context,
                                 const ToolShellView&      view,
                                 const UiLayoutSpec&       layout,
                                 bool                      visible)
    {
        updateRoot(context, layout, visible);
        const bool                             world = visible && view.activeWorkspace == ToolWorkspace::World;
        std::vector<gts::ui::UiDropdownOption> options;
        uint32_t                               active = 0;
        for (const auto& scene : view.scenes)
        {
            const auto index = static_cast<uint32_t>(options.size() + 1);
            options.push_back({index, scene.primary});
            if (scene.selected)
                active = index;
        }
        scenes.sync(context, options, active);
        gts::ui::setWidgetState(context, scenes.root(), world, world && !options.empty(), world);
        const bool particleWorkspace = view.editingEffect;
        const bool assets            = view.activeWorkspace == ToolWorkspace::Assets && !view.editingEffect;
        const bool assetEditing = assets && !view.prefabSelected &&
                                  (view.documentDirty || view.canUndo || view.canRedo || view.colliderFilter.solids);
        sceneCaption.setText(context, particleWorkspace ? "Effect" : assets ? "Asset" : "Scene");
        sceneLabel.setText(context, particleWorkspace ? view.particleTitle : view.assetTitle);
        auto groupLayout        = context.document.findNode(sceneGroup.root())->layout;
        groupLayout.anchorMax.x = particleWorkspace ? .4f : assets && !view.isolated && !assetEditing ? .38f : .30f;
        context.ui.setLayout(context.surface, sceneGroup.root(), groupLayout);
        workspaceInfo.setVisible(context,
                                 visible && ((assets && !view.textureSelected && !view.prefabSelected &&
                                              !assetEditing && view.previewMessage.empty()) ||
                                             (particleWorkspace && view.particleLoaded)));
        if (assets)
        {
            context.ui.setLayout(context.surface, workspaceInfo.root(), toolui::rect(0.39f, 0, 0.31f, 1));
            workspaceInfo.setText(context, "Drag to orbit   |   Scroll to zoom");
        }
        else if (particleWorkspace)
        {
            auto countLayout                        = toolui::rect(0.81f, 0, 0.175f, 1);
            countLayout.constraints.preferredWidth  = {UiLayoutUnit::Percent, 1};
            countLayout.constraints.preferredHeight = {UiLayoutUnit::Percent, 1};
            context.ui.setLayout(context.surface, workspaceInfo.root(), countLayout);
            workspaceInfo.setText(context,
                                  std::to_string(view.previewRenderedParticles) + " / " +
                                      std::to_string(view.previewMaxParticles) + " particles");
        }
        sceneGroup.setVisible(context, visible);
        // Previously: Assets uses only the right half of the shared four-button group.
        // Asset playback now lives with the timeline in the inspector.
        const bool showActions   = visible && (particleWorkspace || assetEditing);
        auto       actionLayout  = context.document.findNode(actionGroup.root())->layout;
        actionLayout.anchorMin.x = assetEditing ? 0.30f : 0.40f;
        actionLayout.anchorMax.x = assetEditing ? 0.70f : 0.80f;
        context.ui.setLayout(context.surface, actionGroup.root(), actionLayout);
        actionGroup.setVisible(context, showActions);
        sceneCaption.setVisible(context, visible);
        sceneLabel.setVisible(context, visible && !world);
        if (assetEditing)
        {
            actions.sync(context,
                         0,
                         showActions,
                         "Save",
                         view.documentDirty && !view.assetMissing,
                         false,
                         ToolButtonStyle::Change);
            actions.sync(context,
                         1,
                         showActions,
                         view.assetMissing ? "Discard" : "Revert",
                         view.assetMissing || view.documentDirty,
                         false,
                         ToolButtonStyle::Change);
            actions.sync(context, 2, showActions, "Undo", view.canUndo, false, ToolButtonStyle::Change);
            actions.sync(context, 3, showActions, "Redo", view.canRedo, false, ToolButtonStyle::Change);
        }
        else
        {
            actions.sync(context,
                         0,
                         showActions,
                         "Save",
                         view.particleLoaded && view.particleEditable,
                         false,
                         ToolButtonStyle::Change);
            actions.sync(context, 1, showActions, "Reload", view.particleLoaded, false, ToolButtonStyle::Change);
            actions.sync(context,
                         2,
                         showActions,
                         view.particlePlaying ? "Pause" : "Play",
                         view.particleLoaded,
                         false,
                         ToolButtonStyle::Inspect);
            actions.sync(context, 3, showActions, "Restart", view.particleLoaded, false, ToolButtonStyle::Inspect);
        }
        syncToolButton(context,
                       editPrefab,
                       visible && assets && view.prefabSelected,
                       "Edit in World",
                       true,
                       false,
                       ToolButtonStyle::Inspect);
        syncToolButton(context,
                       place,
                       visible && assets && !view.textureSelected && !view.surfaceSelected,
                       "Add to World",
                       view.canPlace,
                       false,
                       ToolButtonStyle::Add);
        const bool editing = world || (visible && view.isolated);
        syncToolButton(context,
                       viewport,
                       world,
                       view.maximized ? "Restore  F11" : "Focus  F11",
                       true,
                       view.maximized,
                       ToolButtonStyle::Inspect);
        syncToolButton(
            context, reloadScene, world, "Reload", !view.activeSceneName.empty(), false, ToolButtonStyle::Change);
        if (visible)
            confirmReload.sync(context);
        else
            confirmReload.close(context);
        constexpr std::array modes{"Move", "Rotate", "Scale"};
        for (size_t i = 0; i < modes.size(); ++i)
            worldActions.sync(context, i, editing, modes[i], view.gizmos, static_cast<size_t>(view.gizmoMode) == i);
        worldActions.sync(context, 3, editing, "Snap", view.gizmos, view.snap);
        worldActions.sync(context, 4, editing, "Undo", view.canUndo, false, ToolButtonStyle::Change);
        worldActions.sync(context, 5, editing, "Redo", view.canRedo, false, ToolButtonStyle::Change);
        overlays.update(context, world && view.debugGuidesAvailable, view.overlays);
        syncToolButton(context,
                       colliderGuides,
                       visible && assets && !view.textureSelected && !view.prefabSelected && view.debugGuidesAvailable,
                       "Colliders",
                       true,
                       view.colliderFilter.solids);
    }

    void ToolToolbarPane::onEvent(gts::ui::UiWidgetContext& context,
                                  UiEvent&                  event,
                                  ToolCommandQueue&         commands,
                                  const ToolShellView&      view)
    {
        if (confirmReload.onEvent(context, event, commands))
            return;
        if (view.activeWorkspace == ToolWorkspace::World)
        {
            scenes.onEvent(context, event);
            if (const auto choice = scenes.consumeSelection(); choice && *choice && *choice <= view.scenes.size())
            {
                const auto& scene = view.scenes[*choice - 1];
                if (!scene.selected)
                {
                    ToolCommand load(ToolCommandType::LoadScene);
                    load.value = scene.id;
                    if (view.documentDirty)
                        confirmReload.open(
                            context,
                            font,
                            std::move(load),
                            {"Change scene?", "Discard unsaved edits and open " + scene.primary + "?", "", "Discard"});
                    else
                        commands.push(std::move(load));
                }
                return;
            }
        }
        viewport.onEvent(context, event);
        if (viewport.consumePressed())
        {
            commands.push(ToolCommandType::ToggleViewport);
            return;
        }
        reloadScene.onEvent(context, event);
        if (reloadScene.consumePressed())
        {
            if (view.documentDirty)
                confirmReload.open(context,
                                   font,
                                   ToolCommandType::ReloadScene,
                                   {"Reload scene?", "Discard unsaved changes and restart this scene?", "", "Reload"});
            else
                commands.push(ToolCommandType::ReloadScene);
            return;
        }
        if (overlays.onEvent(context, event, commands, font))
            return;
        editPrefab.onEvent(context, event);
        if (editPrefab.consumePressed())
            commands.push(ToolCommandType::EditPrefab);
        place.onEvent(context, event);
        if (place.consumePressed())
            commands.push(ToolCommandType::PlaceAsset);
        worldActions.onEvent(context, event);
        for (size_t i = 0; i < 3; ++i)
        {
            if (worldActions.consumePressed(i))
            {
                ToolCommand command(ToolCommandType::SetGizmoMode);
                command.index = i;
                commands.push(std::move(command));
            }
        }
        if (worldActions.consumePressed(3))
            commands.push(ToolCommandType::ToggleSnap);
        if (worldActions.consumePressed(4))
            commands.push(ToolCommandType::Undo);
        if (worldActions.consumePressed(5))
            commands.push(ToolCommandType::Redo);
        colliderGuides.onEvent(context, event);
        if (colliderGuides.consumePressed())
            commands.push({ToolCommandType::ToggleAssetColliders});

        actions.onEvent(context, event);

        const bool assets = view.activeWorkspace == ToolWorkspace::Assets && !view.editingEffect;
        if (actions.consumePressed(0))
            commands.push(assets ? ToolCommandType::SaveAsset : ToolCommandType::SaveParticleEffect);
        if (actions.consumePressed(1))
        {
            const auto reload =
                assets ? (view.assetMissing ? ToolCommandType::CloseDocument : ToolCommandType::RevertAsset)
                       : ToolCommandType::ReloadParticleEffect;
            if (assets ? view.documentDirty : view.particleDirty)
                confirmReload.open(context,
                                   font,
                                   reload,
                                   {"Reload from disk?",
                                    "Discard unsaved edits to this document?",
                                    "",
                                    "Discard",
                                    assets ? !view.assetMissing : view.particleEditable});
            else
                commands.push(reload);
        }
        if (actions.consumePressed(2))
            commands.push(assets ? ToolCommandType::Undo : ToolCommandType::ToggleParticlePlayback);
        if (actions.consumePressed(3))
            commands.push(assets ? ToolCommandType::Redo : ToolCommandType::RestartParticlePreview);
    }

    void ToolToolbarPane::destroy(gts::ui::UiWidgetContext& context)
    {
        confirmReload.close(context);
        reloadScene.destroy(context);
        viewport.destroy(context);
        sceneCaption.destroy(context);
        sceneLabel.destroy(context);
        scenes.destroy(context);
        workspaceInfo.destroy(context);
        actions.destroy(context);
        overlays.destroy(context);
        colliderGuides.destroy(context);
        editPrefab.destroy(context);
        place.destroy(context);
        worldActions.destroy(context);
        actionGroup.destroy(context);
        sceneGroup.destroy(context);
        destroyRoot(context);
    }

    StatusBarPane::StatusBarPane()
        : ToolPaneBase({ToolPaneId::StatusBar, ToolDockArea::StatusBar, "Status", true, true, true})
    {
    }

    void StatusBarPane::build(gts::ui::UiWidgetContext& context,
                              UiHandle                  parent,
                              BitmapFont*               font,
                              const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, transparent(), false);
        particleInfo.build(context,
                           content(),
                           label("",
                                 toolui::rect(0.48f, 0, 0.505f, 1),
                                 ToolTheme::mutedText,
                                 ToolTheme::smallTextScale,
                                 UiHorizontalAlign::Right));
        status.build(context,
                     content(),
                     label("", toolui::rect(0.014f, 0, 0.96f, 1), ToolTheme::statusText, ToolTheme::smallTextScale));
    }

    void StatusBarPane::update(gts::ui::UiWidgetContext& context,
                               const ToolShellView&      view,
                               const UiLayoutSpec&       layout,
                               bool                      visible)
    {
        updateRoot(context, layout, visible);
        const bool showInfo = visible && view.editingEffect && view.particleLoaded;
        particleInfo.setVisible(context, showInfo);
        if (showInfo)
        {
            std::string info = view.particleDirty ? "Unsaved changes  |  " : "";
            info += toolui::fixed(view.previewTimeScale, 2) + "x  |  ";
            if (view.previewLooping)
                info += "Loop  |  ";
            particleInfo.setText(context, info + toolui::compact(view.particlePath, 44));
        }
        context.ui.setLayout(context.surface, status.root(), toolui::rect(0.014f, 0, showInfo ? 0.45f : 0.96f, 1));
        status.setText(context, view.status);
    }

    void StatusBarPane::onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) {}

    void StatusBarPane::destroy(gts::ui::UiWidgetContext& context)
    {
        status.destroy(context);
        particleInfo.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
