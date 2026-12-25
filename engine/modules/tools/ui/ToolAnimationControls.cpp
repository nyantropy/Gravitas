#include "ToolAnimationControls.h"

#include <array>
#include <cstddef>
#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"
#include "UiNavigationGraph.h"
#include "UiNode.h"
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::tools
{
    namespace
    {
        struct PlaybackAction
        {
            const char*     label;
            ToolCommandType command;
            bool            reverse;
        };

        constexpr std::array actions{
            PlaybackAction{"Jump to start", ToolCommandType::SeekAssetPreview, true},
            PlaybackAction{"Previous sample", ToolCommandType::StepAssetPreview, true},
            PlaybackAction{"Play backwards", ToolCommandType::ToggleAssetPlayback, true},
            PlaybackAction{"Play forwards", ToolCommandType::ToggleAssetPlayback, false},
            PlaybackAction{"Next sample", ToolCommandType::StepAssetPreview, false},
            PlaybackAction{"Jump to end", ToolCommandType::SeekAssetPreview, false},
        };
    } // namespace

    ToolAnimationControls::ToolAnimationControls(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font)
        : buttons(actions.size())
    {
        gts::ui::UiStackDesc stack;
        stack.axis                               = UiLayoutAxis::Horizontal;
        stack.mainAxisAlignment                  = UiLayoutAlignment::Center;
        stack.crossAxisAlignment                 = UiLayoutAlignment::Center;
        stack.layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 40};
        stack.layout.stackGapPixels              = 4;
        row.build(context, parent, stack);

        gts::ui::UiPanelDesc panel;
        panel.styleClass.clear();
        tooltip.build(context, context.ui.floatingRoot(context.surface), panel);
        toolui::setSurfacePayload(context.ui, context.surface, tooltip.root(), toolui::SurfaceRole::Overlay);
        caption.build(
            context,
            tooltip.content(),
            toolLabel(
                font, "", gts::ui::fillLayout(), ToolTheme::text, ToolTheme::bodyTextScale, UiHorizontalAlign::Center));

        UiLayoutSpec size;
        size.constraints.preferredWidth  = {UiLayoutUnit::Pixels, 40};
        size.constraints.preferredHeight = {UiLayoutUnit::Pixels, 30};
        auto desc                        = toolButton(font, "", size, ToolTheme::buttonTextScale);
        desc.tooltip                     = tooltip.root();

        auto icon                            = gts::ui::fillLayout();
        icon.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 20};
        icon.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 20};
        icon.constraints.horizontalAlignment = UiLayoutAlignment::Center;
        icon.constraints.verticalAlignment   = UiLayoutAlignment::Center;
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            auto& button = buttons[i];
            button.widget.build(context, row.root(), desc);
            if (i > 0)
            {
                // The wide time slider would otherwise win the spatial search between the play buttons.
                auto&      navigation = *context.ui.navigationGraph(context.surface);
                const auto previous   = buttons[i - 1].widget.root();
                navigation.setNeighbor(previous, UiNavigationDirection::Right, button.widget.root());
                navigation.setNeighbor(button.widget.root(), UiNavigationDirection::Left, previous);
            }
            // Keep the text as the accessible label and activation announcement.
            gts::ui::setWidgetState(context, button.widget.label(), false, false, false);
            const std::size_t count = actions[i].command == ToolCommandType::ToggleAssetPlayback ? 3 : 4;
            for (std::size_t j = 0; j < count; ++j)
            {
                auto& stroke = button.strokes[j];
                stroke       = context.ui.createNode(context.surface, UiNodeType::Line, button.widget.root());
                context.ui.setLayout(context.surface, stroke, icon);
                gts::ui::setWidgetState(context, stroke, true, false, false);
            }
        }
    }

    void ToolAnimationControls::sync(gts::ui::UiWidgetContext& context, TimelinePlayback playback)
    {
        const auto& metrics = context.document.surfaceMetrics();
        const auto  owner   = context.ui.syncTooltip(
            context.surface, tooltip.root(), {metrics.normalizedWidth(148), metrics.normalizedHeight(30)});
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            auto&       button = buttons[i];
            const auto& action = actions[i];
            const bool  play   = action.command == ToolCommandType::ToggleAssetPlayback;
            const bool  pause =
                play && playback == (action.reverse ? TimelinePlayback::Reverse : TimelinePlayback::Forward);
            const auto* label = pause ? "Pause" : action.label;
            syncToolButton(context, button.widget, true, label, true, pause);
            if (owner == button.widget.root())
                caption.setText(context, label);

            const auto& text  = *context.document.findNode(button.widget.label());
            const auto  color = context.document.resolveTextData(text, context.ui.theme(context.surface)).color;
            const auto  line  = [&](std::size_t index, UiVec2 start, UiVec2 end)
            {
                context.ui.setPayload(context.surface,
                                      button.strokes[index],
                                      UiLineData{start, end, color, metrics.normalizedWidth(pause ? 3 : 2)});
            };
            gts::ui::setWidgetState(context, button.strokes[2], !pause, false, false);
            if (pause)
            {
                line(0, {0.35f, 0.18f}, {0.35f, 0.82f});
                line(1, {0.65f, 0.18f}, {0.65f, 0.82f});
                continue;
            }

            // Jumps put the bar ahead of the arrow, sample steps put it behind.
            const float  direction = action.reverse ? -1.0f : 1.0f;
            const float  barSide   = action.command == ToolCommandType::SeekAssetPreview ? direction : -direction;
            const float  center    = 0.5f + (play ? direction * 0.05f : -barSide * 0.10f);
            const float  back      = center - direction * 0.25f;
            const UiVec2 tip{center + direction * (play ? 0.30f : 0.25f), 0.5f};
            line(0, {back, 0.20f}, tip);
            line(1, {back, 0.80f}, tip);
            line(2, {back, 0.15f}, {back, 0.85f});
            if (!play)
            {
                const float bar = 0.5f + barSide * 0.36f;
                line(3, {bar, 0.15f}, {bar, 0.85f});
            }
        }
    }

    void ToolAnimationControls::onEvent(gts::ui::UiWidgetContext& context,
                                        UiEvent&                  event,
                                        std::size_t               clipId,
                                        float                     duration,
                                        ToolCommandQueue&         commands)
    {
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            auto& button = buttons[i].widget;
            button.onEvent(context, event);
            if (!button.consumePressed())
                continue;
            const auto& action = actions[i];
            ToolCommand command(action.command);
            command.index = clipId;
            if (action.command == ToolCommandType::SeekAssetPreview)
                command.floatValue = action.reverse ? 0 : duration;
            else
                command.boolValue = action.reverse;
            commands.push(command);
            return;
        }
    }

    void ToolAnimationControls::destroy(gts::ui::UiWidgetContext& context)
    {
        tooltip.destroy(context);
        row.destroy(context);
    }
} // namespace gts::tools
