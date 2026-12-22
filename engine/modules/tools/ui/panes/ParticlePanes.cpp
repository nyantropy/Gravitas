#include "ParticlePanes.h"
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include "GtsKey.h"
#include "ToolStringUtils.h"
#include "UiModalManager.h"

namespace gts::tools
{
    struct ParticleAction
    {
        ToolCommandType command;
        const char*     label;
        const char*     title;
        float           start;
        float           width;
    };

    static bool isFileAction(ToolCommandType command)
    {
        return command == ToolCommandType::NewParticleEffect || command == ToolCommandType::SaveParticleEffectAs;
    }

    static constexpr std::array particleActions = {
        ParticleAction{ToolCommandType::NewParticleEffect, "New effect", "New effect", 0.0f, 0.49f},
        ParticleAction{ToolCommandType::SaveParticleEffectAs, "Save as", "Save effect as", 0.51f, 0.49f},
        ParticleAction{ToolCommandType::AddEmitter, "Add", "Add emitter", 0.0f, 0.16f},
        ParticleAction{ToolCommandType::DuplicateEmitter, "Duplicate", "Duplicate emitter", 0.175f, 0.29f},
        ParticleAction{ToolCommandType::RenameEmitter, "Rename", "Rename emitter", 0.48f, 0.25f},
        ParticleAction{ToolCommandType::RemoveEmitter, "Remove", "Remove emitter?", 0.745f, 0.255f},
    };

    EffectHierarchyPane::EffectHierarchyPane()
        : ToolPaneBase({ToolPaneId::EffectHierarchy, ToolDockArea::Left, "Effect Hierarchy", false, true, false})
    {
    }

    void EffectHierarchyPane::build(gts::ui::UiWidgetContext& context,
                                    UiHandle                  parent,
                                    BitmapFont*               font,
                                    const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        static_assert(particleActions.size() == std::tuple_size_v<decltype(actions)>);
        ToolListSectionDesc section;
        section.stackLayout        = {};
        section.headerHeightPixels = 36.0f;
        section.rowHeightPixels    = 30.0f;

        for (const bool files : {true, false})
        {
            const UiHandle group  = context.ui.createNode(context.surface, UiNodeType::Container, content());
            auto           column = toolui::rect(0.05f, files ? 0.0f : 0.59f, 0.92f, files ? 0.59f : 0.41f);
            column.layoutMode     = UiLayoutMode::Dock;
            context.ui.setLayout(context.surface, group, column);
            gts::ui::setWidgetState(context, group, true, true, false);

            const UiHandle row = context.ui.createNode(context.surface, UiNodeType::Container, group);
            UiLayoutSpec   rowLayout;
            rowLayout.dock                        = UiDockEdge::Top;
            rowLayout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 46.0f};
            context.ui.setLayout(context.surface, row, rowLayout);
            gts::ui::setWidgetState(context, row, true, true, false);
            for (size_t i = 0; i < actions.size(); ++i)
            {
                const auto& action = particleActions[i];
                if (isFileAction(action.command) != files)
                    continue;
                auto desc = button(
                    action.label, toolui::rect(action.start, 0.22f, action.width, 0.68f), ToolTheme::buttonTextScale);
                desc.accessibilityName = action.title;
                actions[i].build(context, row, desc);
            }
            section.title = files ? "Effects" : "Emitters";
            (files ? effects : emitters).build(context, group, font, section);
        }
    }

    void EffectHierarchyPane::update(gts::ui::UiWidgetContext& context,
                                     const ToolShellView&      view,
                                     const UiLayoutSpec&       layout,
                                     bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
        {
            closeDialog(context);
            return;
        }

        effects.sync(context, view.effects);
        emitters.sync(context, view.emitters);
        for (size_t i = 0; i < actions.size(); ++i)
        {
            const auto& action  = particleActions[i];
            bool        enabled = view.particleLoaded;
            if (action.command == ToolCommandType::NewParticleEffect)
                enabled = !view.particleDirty;
            else if (action.command == ToolCommandType::RemoveEmitter)
                enabled = view.emitters.size() > 1;
            syncToolButton(context, actions[i], true, action.label, enabled, false);
        }
        if (modal != UI_INVALID_MODAL)
        {
            if (name.valid())
            {
                name.sync(context, pending.value);
                styleToolField(context, name);
            }
            const bool ready = !name.valid() || pending.value.find_first_not_of(' ') != std::string::npos;
            syncToolButton(context, confirm, true, confirmText, ready, ready);
            syncToolButton(context, cancel, true, "Cancel", true, false);
        }
    }

    void EffectHierarchyPane::onEvent(gts::ui::UiWidgetContext& context,
                                      UiEvent&                  event,
                                      ToolCommandQueue&         commands,
                                      const ToolShellView&      view)
    {
        if (event.consumed || event.phase != UiEventPhase::Target)
            return;
        if (modal != UI_INVALID_MODAL)
        {
            const bool fieldKey = name.valid() && event.target == name.root() && event.type == UiEventType::KeyDown;
            const auto key      = static_cast<GtsKey>(event.keyCode);
            if (name.valid())
            {
                name.onEvent(context, event);
                if (name.consumeTextChanged())
                    pending.value = name.text();
            }
            confirm.onEvent(context, event);
            cancel.onEvent(context, event);
            if (cancel.consumePressed() || event.type == UiEventType::NavigationCancel ||
                (fieldKey && key == GtsKey::Escape) ||
                (event.type == UiEventType::PointerClick && event.target == overlay))
            {
                closeDialog(context);
                event.consume();
            }
            else if (confirm.consumePressed() || (fieldKey && key == GtsKey::Enter))
            {
                if (name.valid() && pending.value.find_first_not_of(' ') == std::string::npos)
                {
                    name.beginEditing(context);
                    return;
                }
                commands.push(std::move(pending));
                closeDialog(context);
                event.consume();
            }
            return;
        }

        effects.onEvent(context, event);
        emitters.onEvent(context, event);

        size_t rowIndex = 0;
        if (effects.consumeRowPressed(rowIndex) && rowIndex < view.effects.size() && !view.effects[rowIndex].selected)
        {
            ToolCommand command;
            command.type  = ToolCommandType::OpenParticleEffect;
            command.value = view.effects[rowIndex].id;
            commands.push(std::move(command));
        }

        if (emitters.consumeRowPressed(rowIndex) && rowIndex < view.emitters.size())
        {
            ToolCommand command;
            command.type  = ToolCommandType::SelectEmitter;
            command.index = rowIndex;
            commands.push(command);
        }

        for (size_t i = 0; i < actions.size(); ++i)
        {
            actions[i].onEvent(context, event);
            if (!actions[i].consumePressed())
                continue;

            const auto& action  = particleActions[i];
            pending             = ToolCommand(action.command);
            confirmText         = action.command == ToolCommandType::NewParticleEffect ? "Create" : action.label;
            const bool remove   = action.command == ToolCommandType::RemoveEmitter;
            const bool file     = isFileAction(action.command);
            const auto selected = std::ranges::find(view.emitters, true, &ToolSelectableRowData::selected);
            if (action.command == ToolCommandType::SaveParticleEffectAs)
                pending.value = toolui::stemName(view.particlePath) + "_copy";
            else if (selected != view.emitters.end() && action.command == ToolCommandType::RenameEmitter)
                pending.value = selected->primary;
            else if (selected != view.emitters.end() && action.command == ToolCommandType::DuplicateEmitter)
                pending.value = selected->primary + " copy";

            overlay = context.ui.createNode(context.surface, UiNodeType::Rect, context.compositionRoot);
            context.ui.setLayout(context.surface, overlay, gts::ui::fillLayout());
            toolui::setRectPayload(context.ui, context.surface, overlay, {0, 0, 0, 0.48f});
            gts::ui::setWidgetState(context, overlay, true, true, true);
            const auto panel                    = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
            auto       box                      = gts::ui::fillLayout();
            box.constraints.horizontalAlignment = UiLayoutAlignment::Center;
            box.constraints.verticalAlignment   = UiLayoutAlignment::Center;
            box.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 400};
            box.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 180};
            context.ui.setLayout(context.surface, panel, box);
            toolui::setSurfacePayload(context.ui, context.surface, panel, toolui::SurfaceRole::Overlay);
            gts::ui::setWidgetState(context, panel, true, true, true);

            gts::ui::UiLabelWidget title;
            title.build(context,
                        panel,
                        label(action.title,
                              toolui::rect(0.06f, 0.06f, 0.88f, 0.18f),
                              ToolTheme::text,
                              ToolTheme::headerTextScale));
            gts::ui::UiLabelWidget hint;
            std::string            prompt = file ? "Project file   /   resources/particles/*.json" : "Emitter name";
            if (remove && selected != view.emitters.end())
                prompt = selected->primary;
            hint.build(context,
                       panel,
                       label(prompt,
                             toolui::rect(0.06f, 0.26f, 0.88f, remove ? 0.36f : 0.14f),
                             ToolTheme::mutedText,
                             ToolTheme::bodyTextScale));
            if (!remove)
            {
                auto desc              = button(file ? "File name" : "Emitter name",
                                                toolui::rect(0.06f, 0.43f, 0.88f, 0.19f),
                                                ToolTheme::bodyTextScale);
                desc.accessibilityName = desc.text;
                name.build(context, panel, desc);
                name.sync(context, pending.value);
            }
            cancel.build(
                context, panel, button("Cancel", toolui::rect(0.38f, 0.72f, 0.26f, 0.18f), ToolTheme::buttonTextScale));
            confirm.build(context,
                          panel,
                          button(confirmText, toolui::rect(0.66f, 0.72f, 0.28f, 0.18f), ToolTheme::buttonTextScale));
            UiModalDesc dialog;
            dialog.owner           = overlay;
            dialog.initialFocus    = remove ? cancel.root() : name.root();
            dialog.dismissOnCancel = false;
            modal                  = context.ui.pushModal(context.surface, dialog);
            if (!remove)
                name.beginEditing(context);
            return;
        }
    }

    void EffectHierarchyPane::closeDialog(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        context.ui.popModal(context.surface, modal);
        if (name.valid())
            name.destroy(context);
        confirm.destroy(context);
        cancel.destroy(context);
        context.ui.removeNode(context.surface, overlay);
        modal   = UI_INVALID_MODAL;
        overlay = UI_INVALID_HANDLE;
    }

    void EffectHierarchyPane::destroy(gts::ui::UiWidgetContext& context)
    {
        effects.destroy(context);
        emitters.destroy(context);
        closeDialog(context);
        for (auto& action : actions)
            action.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
