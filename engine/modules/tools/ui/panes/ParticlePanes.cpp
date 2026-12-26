#include "ParticlePanes.h"
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include "ToolStringUtils.h"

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
            dialog.close(context);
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
        dialog.sync(context);
    }

    void EffectHierarchyPane::onEvent(gts::ui::UiWidgetContext& context,
                                      UiEvent&                  event,
                                      ToolCommandQueue&         commands,
                                      const ToolShellView&      view)
    {
        if (event.consumed || event.phase != UiEventPhase::Target || dialog.onEvent(context, event, commands))
            return;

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

            const auto& action = particleActions[i];
            ToolCommand pending(action.command);
            const auto  confirmText = action.command == ToolCommandType::NewParticleEffect ? "Create" : action.label;
            const bool  remove      = action.command == ToolCommandType::RemoveEmitter;
            const bool  file        = isFileAction(action.command);
            const auto  selected    = std::ranges::find(view.emitters, true, &ToolSelectableRowData::selected);
            if (action.command == ToolCommandType::SaveParticleEffectAs)
                pending.value = toolui::stemName(view.particlePath) + "_copy";
            else if (selected != view.emitters.end() && action.command == ToolCommandType::RenameEmitter)
                pending.value = selected->primary;
            else if (selected != view.emitters.end() && action.command == ToolCommandType::DuplicateEmitter)
                pending.value = selected->primary + " copy";

            ToolCommandDialogDesc desc{action.title, "Emitter name", "Emitter name", confirmText};
            if (file)
            {
                desc.prompt = "Project file   /   resources/particles/*.json";
                desc.field  = "File name";
            }
            else if (remove)
            {
                if (selected != view.emitters.end())
                    desc.prompt = selected->primary;
                desc.field.clear();
            }
            dialog.open(context, font, std::move(pending), desc);
            return;
        }
    }

    void EffectHierarchyPane::destroy(gts::ui::UiWidgetContext& context)
    {
        effects.destroy(context);
        emitters.destroy(context);
        dialog.close(context);
        for (auto& action : actions)
            action.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
