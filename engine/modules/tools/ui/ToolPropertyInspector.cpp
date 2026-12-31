#include "ToolPropertyInspector.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#include "ColliderInspector.h"
#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolPropertyTypes.h"
#include "ToolStringUtils.h"
#include "ToolTheme.h"
#include "UiSliderWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
    static constexpr float PropertyRowHeight = 34.0f;

    void ToolPropertyRow::build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, float labelWidth)
    {
        gts::ui::UiPanelDesc desc;
        desc.layout.layoutMode = UiLayoutMode::Stack;
        desc.styleClass.clear();
        desc.interactable = false;
        rowPanel.build(context, parent, desc);
        UiLayoutSpec controls;
        controls.constraints.minHeight = {UiLayoutUnit::Pixels, PropertyRowHeight};
        context.ui.setLayout(context.surface, rowPanel.content(), controls);
        toolui::setRectPayload(context.ui, context.surface, rowPanel.root(), {0, 0, 0, 0});

        fieldStart                           = labelWidth + 0.005f;
        auto layout                          = toolui::rect(0, 0, labelWidth, 1);
        layout.constraints.preferredHeight   = {UiLayoutUnit::Content, 0};
        layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        name.build(
            context,
            rowPanel.content(),
            toolLabel(font, "", layout, ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Left, 0));
        value.build(
            context,
            rowPanel.content(),
            toolLabel(font, "", layout, ToolTheme::text, ToolTheme::bodyTextScale, UiHorizontalAlign::Right, 0));
    }

    float
    ToolPropertyRow::sync(gts::ui::UiWidgetContext& context, BitmapFont* font, const ToolPropertyDescriptor& descriptor)
    {
        if (property.id != descriptor.id)
            destroyEditors(context);
        property                 = descriptor;
        const bool  editable     = property.enabled && !property.readOnly;
        const bool  action       = property.kind == ToolPropertyKind::Action;
        const bool  showToggle   = editable && (property.kind == ToolPropertyKind::Bool || action);
        const bool  showDropdown = editable && property.kind == ToolPropertyKind::Enum;
        const bool  timeline     = property.kind == ToolPropertyKind::Timeline;
        const bool  channel      = property.colorChannel.has_value();
        const bool  showStepper = editable && !channel &&
                                  (property.kind == ToolPropertyKind::Float || property.kind == ToolPropertyKind::Int ||
                                   property.kind == ToolPropertyKind::UInt);
        std::string caption     = property.displayName.empty() ? property.id : property.displayName;

        if (showDropdown)
        {
            if (!dropdown.valid())
            {
                dropdown.build(context,
                               rowPanel.content(),
                               toolDropdown(font, caption, toolui::rect(fieldStart, 0.08f, 0.98f - fieldStart, 0.84f)));
            }
            dropdown.sync(context, property.enumValues, property.uintValue);
            if (!property.textureChoices.empty())
            {
                UiDropTargetDesc drop;
                drop.acceptedPayloadTypes = {"project.texture"};
                drop.canDrop =
                    [choices = property.textureChoices](const UiNode&, const UiDragPayload& payload, float, float)
                {
                    return choices.contains(payload.label);
                };
                context.ui.registerDropTarget(context.surface, dropdown.root(), drop);
            }
            else
                context.ui.unregisterDropTarget(context.surface, dropdown.root());
        }
        else if (dropdown.valid())
            dropdown.destroy(context);

        float displayed = property.floatValue;
        if (editable && (timeline || property.showSlider || channel))
        {
            if (!slider.valid())
            {
                gts::ui::UiSliderDesc desc;
                if (channel)
                    desc.layout = toolui::rect(0.20f, 0.18f, 0.50f, 0.64f);
                else
                    desc.layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 22.0f};
                desc.accessibilityName = caption;
                desc.liveUpdate        = timeline;
                desc.trackColor        = ToolTheme::border;
                desc.fillColor         = channel ? property.colorChannel->fill : ToolTheme::accent;
                desc.thumbColor        = channel ? ToolTheme::text : ToolTheme::focus;
                desc.focusColor        = ToolTheme::text;
                slider.build(context, channel ? rowPanel.content() : rowPanel.root(), desc);
            }
            displayed =
                slider.sync(context, property.floatValue, property.minFloat, property.maxFloat, property.floatStep);
        }
        else if (slider.valid())
            slider.destroy(context);

        if (timeline && editable)
        {
            if (!animation)
                animation = std::make_unique<ToolAnimationControls>(context, rowPanel.root(), font);
            animation->sync(context, property.playback);
        }

        const bool showNumber =
            editable && (property.kind == ToolPropertyKind::Float || property.kind == ToolPropertyKind::UInt);
        if (showNumber)
        {
            if (!number.valid())
            {
                const auto layout      = channel ? toolui::rect(0.725f, 0.08f, 0.255f, 0.84f)
                                                 : toolui::rect(fieldStart, 0.08f, 0.72f - fieldStart, 0.84f);
                auto       desc        = toolButton(font, "", layout, ToolTheme::bodyTextScale);
                desc.accessibilityName = property.displayName;
                number.build(context, rowPanel.content(), desc);
            }
            const bool isUnsigned = property.kind == ToolPropertyKind::UInt;
            if (isUnsigned)
                number.syncUnsigned(context, property.uintValue, property.minUInt, property.maxUInt);
            else
                number.sync(context, displayed, property.minFloat, property.maxFloat);
            const bool invalid = number.invalid();
            if (invalid && isUnsigned)
                caption += "\n" + std::to_string(property.minUInt) + " to " + std::to_string(property.maxUInt);
            else if (invalid)
            {
                const int precision = channel ? 0 : 2;
                caption += "\n" + toolui::fixed(property.minFloat, precision) + " to " +
                           toolui::fixed(property.maxFloat, precision);
            }
            styleToolField(context, number, invalid);
        }
        else if (number.valid())
            number.destroy(context);

        auto        labelLayout = context.document.findNode(name.root())->layout;
        const float labelRight  = showToggle ? 0.73f : fieldStart - 0.005f;
        if (labelLayout.anchorMax.x != labelRight)
        {
            labelLayout.anchorMax.x = labelRight;
            context.ui.setLayout(context.surface, name.root(), labelLayout);
        }
        name.setText(context, caption);
        const bool showValue = !showNumber && !showToggle && !showDropdown;
        value.setVisible(context, showValue);
        if (showValue)
        {
            auto layout        = context.document.findNode(name.root())->layout;
            layout.anchorMin.x = layout.anchorMax.x + 0.01f;
            layout.anchorMax.x = showStepper ? 0.705f : 0.98f;
            context.ui.setLayout(context.surface, value.root(), layout);
            value.setText(context, valueText(property));
            toolui::setTextColor(context.ui,
                                 context.surface,
                                 value.root(),
                                 property.enabled ? ToolTheme::text : ToolTheme::disabledText);
        }

        if (showToggle && !toggle.valid())
            toggle.build(context,
                         rowPanel.content(),
                         toolButton(font, "", toolui::rect(0.74f, 0.08f, 0.24f, 0.84f), ToolTheme::buttonTextScale));
        if (toggle.valid())
            syncToolButton(context,
                           toggle,
                           showToggle,
                           action ? property.textValue : (property.boolValue ? "On" : "Off"),
                           showToggle,
                           property.boolValue,
                           action ? commandButtonStyle(property.command) : ToolButtonStyle::Action);
        if (showStepper && !decrement.valid())
        {
            decrement.build(
                context,
                rowPanel.content(),
                toolButton(font, "-", toolui::rect(0.74f, 0.08f, 0.11f, 0.84f), ToolTheme::buttonTextScale));
            increment.build(
                context,
                rowPanel.content(),
                toolButton(font, "+", toolui::rect(0.87f, 0.08f, 0.11f, 0.84f), ToolTheme::buttonTextScale));
        }
        if (decrement.valid())
        {
            syncToolButton(context, decrement, showStepper, "-", showStepper, false);
            syncToolButton(context, increment, showStepper, "+", showStepper, false);
        }
        return displayed;
    }

    void ToolPropertyRow::onEvent(gts::ui::UiWidgetContext& context,
                                  UiEvent&                  event,
                                  ToolCommandQueue&         commands,
                                  ToolCommandDialog&        dialog,
                                  BitmapFont*               font)
    {
        if (property.readOnly || !property.enabled)
            return;

        if (dropdown.valid())
        {
            if (event.type == UiEventType::DragDrop && event.target == dropdown.root() &&
                event.dragPayload.type == "project.texture")
            {
                const auto choice = property.textureChoices.find(event.dragPayload.label);
                if (choice != property.textureChoices.end())
                    commitUnsigned(commands, choice->second);
                event.consume();
                return;
            }
            dropdown.onEvent(context, event);
            if (const auto selected = dropdown.consumeSelection())
                commitUnsigned(commands, *selected);
            return;
        }
        if (!rowPanel.contains(event))
            return;

        if (slider.valid() && slider.contains(event))
        {
            slider.onEvent(context, event);
            if (const auto committed = slider.consumeCommittedValue())
                commitFloat(commands, *committed);
            return;
        }

        if (animation)
        {
            animation->onEvent(context, event, property.command.index, property.maxFloat, commands);
            return;
        }

        if (number.valid() && number.contains(event))
        {
            number.onEvent(context, event);
            if (const auto committed = number.consumeCommittedUnsigned())
                commitUnsigned(commands, *committed);
            else if (const auto committed = number.consumeCommittedValue())
                commitFloat(commands, *committed);
            return;
        }

        toggle.onEvent(context, event);
        decrement.onEvent(context, event);
        increment.onEvent(context, event);

        if (toggle.consumePressed())
        {
            if (property.dialog)
            {
                dialog.open(context, font, property.command, *property.dialog);
                return;
            }
            ToolCommand command = baseCommand();
            command.boolValue   = !property.boolValue;
            commands.push(command);
        }

        if (decrement.consumePressed())
            emitStepped(commands, -1);
        if (increment.consumePressed())
            emitStepped(commands, 1);
    }

    void ToolPropertyRow::hideAnimationControls(gts::ui::UiWidgetContext& context)
    {
        if (animation)
        {
            animation->destroy(context);
            animation.reset();
        }
    }

    void ToolPropertyRow::destroyEditors(gts::ui::UiWidgetContext& context)
    {
        hideAnimationControls(context);
        if (number.valid())
            number.destroy(context);
        if (slider.valid())
            slider.destroy(context);
        if (dropdown.valid())
            dropdown.destroy(context);
    }

    void ToolPropertyRow::destroy(gts::ui::UiWidgetContext& context)
    {
        destroyEditors(context);
        name.destroy(context);
        value.destroy(context);
        toggle.destroy(context);
        decrement.destroy(context);
        increment.destroy(context);
        rowPanel.destroy(context);
    }

    std::string ToolPropertyRow::valueText(const ToolPropertyDescriptor& descriptor)
    {
        switch (descriptor.kind)
        {
        case ToolPropertyKind::Action:
        case ToolPropertyKind::Label:
        case ToolPropertyKind::ReadOnlyText:
            return descriptor.textValue;
        case ToolPropertyKind::Bool:
            return descriptor.boolValue ? "true" : "false";
        case ToolPropertyKind::Float:
            return toolui::fixed(descriptor.floatValue);
        case ToolPropertyKind::Timeline:
            return toolui::fixed(descriptor.floatValue) + " / " + toolui::fixed(descriptor.maxFloat) + " s";
        case ToolPropertyKind::Int:
            return std::to_string(descriptor.intValue);
        case ToolPropertyKind::UInt:
            return std::to_string(descriptor.uintValue);
        case ToolPropertyKind::Enum:
            for (const auto& option : descriptor.enumValues)
            {
                if (option.value == descriptor.uintValue)
                    return option.label;
            }
            return std::to_string(descriptor.uintValue);
        }
        return {};
    }

    ToolCommand ToolPropertyRow::baseCommand() const
    {
        ToolCommand command = property.command;
        if (command.value.empty() && command.type != ToolCommandType::EditCollider &&
            command.type != ToolCommandType::SetColliderSource)
            command.value = property.id;
        return command;
    }

    void ToolPropertyRow::commitFloat(ToolCommandQueue& commands, float value) const
    {
        // Grabbing the current time still pauses playback.
        if (value == property.floatValue && property.kind != ToolPropertyKind::Timeline)
            return;
        ToolCommand command = baseCommand();
        if (command.type == ToolCommandType::EditCollider)
            std::get<ColliderNumber>(command.collider).value = value;
        else
            command.floatValue = value;
        commands.push(command);
    }

    void ToolPropertyRow::commitUnsigned(ToolCommandQueue& commands, uint32_t value) const
    {
        if (value == property.uintValue)
            return;
        ToolCommand command = baseCommand();
        if (command.type == ToolCommandType::SetColliderSource || command.type == ToolCommandType::EditCollider)
            ColliderInspector::selectOption(command.collider, value);
        else
        {
            command.uintValue = value;
            command.intValue  = static_cast<int32_t>(std::min<uint32_t>(value, std::numeric_limits<int32_t>::max()));
        }
        commands.push(command);
    }

    void ToolPropertyRow::emitStepped(ToolCommandQueue& commands, int direction) const
    {
        switch (property.kind)
        {
        case ToolPropertyKind::Float:
        {
            const float step      = property.floatStep <= 0.0f ? 0.1f : property.floatStep;
            const float nextValue = std::clamp(
                gts::ui::stepValue(property.floatValue, step, direction), property.minFloat, property.maxFloat);
            commitFloat(commands, nextValue);
            return;
        }
        case ToolPropertyKind::Int:
        {
            const int32_t step = property.intStep <= 0 ? 1 : property.intStep;
            const int64_t steppedValue =
                static_cast<int64_t>(property.intValue) + static_cast<int64_t>(step) * direction;
            const int32_t nextValue =
                static_cast<int32_t>(std::clamp<int64_t>(steppedValue, property.minInt, property.maxInt));
            if (nextValue == property.intValue)
                return;

            ToolCommand command = baseCommand();
            command.intValue    = nextValue;
            command.uintValue   = static_cast<uint32_t>(std::max(0, nextValue));
            commands.push(command);
            return;
        }
        case ToolPropertyKind::UInt:
        {
            const uint32_t step = property.uintStep == 0 ? 1u : property.uintStep;
            const int64_t  signedValue =
                static_cast<int64_t>(property.uintValue) + static_cast<int64_t>(step) * static_cast<int64_t>(direction);
            const uint32_t nextValue =
                static_cast<uint32_t>(std::clamp<int64_t>(signedValue, property.minUInt, property.maxUInt));
            commitUnsigned(commands, nextValue);
            return;
        }
        default:
            return;
        }
    }

    void ToolPropertyInspector::build(gts::ui::UiWidgetContext& context, UiHandle parent, const UiLayoutSpec& layout)
    {
        gts::ui::UiScrollViewDesc viewport;
        viewport.layout          = layout;
        viewport.wheelStepPixels = PropertyRowHeight + DefaultEditorTheme.spacing.rowGapPixels;
        viewport.indicatorColor  = ToolTheme::mutedText;
        scroll.build(context, parent, viewport);

        gts::ui::UiStackDesc stack;
        stack.layout = gts::ui::fillLayout();
        content.build(context, scroll.root(), stack);
    }

    void ToolPropertyInspector::sync(gts::ui::UiWidgetContext&               context,
                                     BitmapFont*                             font,
                                     const std::vector<ToolPropertySection>& properties,
                                     bool                                    visible)
    {
        dialogFont = font;
        if (visible)
            dialog.sync(context);
        else
            dialog.close(context);
        // The tooltip floats outside the inspector. Preserve the other editors and scroll position.
        for (auto& section : sections)
        {
            if (!visible || collapsed.contains(section.collapseKey))
                for (auto& row : section.rows)
                    row.hideAnimationControls(context);
        }
        if (!visible)
            return;

        // Keep the unchanged prefix in place. New headers and their rows register in visual order.
        size_t retained = 0;
        while (retained < sections.size() && retained < properties.size() &&
               sections[retained].title == properties[retained].title &&
               sections[retained].collapseKey == properties[retained].collapseKey)
            ++retained;
        if (retained != sections.size() || retained != properties.size())
            scroll.setContentOffset(context, {});
        while (sections.size() > retained)
        {
            for (auto& row : sections.back().rows)
                row.destroy(context);
            sections.back().stack.destroy(context);
            sections.pop_back();
        }

        for (size_t i = 0; i < properties.size(); ++i)
        {
            const auto& group = properties[i];
            if (i == sections.size())
            {
                auto& section       = sections.emplace_back();
                section.title       = group.title;
                section.collapseKey = group.collapseKey;
                gts::ui::UiStackDesc stack;
                stack.layout.stackGapPixels = DefaultEditorTheme.spacing.rowGapPixels;
                section.stack.build(context, content.root(), stack);
                UiLayoutSpec title;
                title.constraints.minHeight = {UiLayoutUnit::Pixels, 42.0f};
                if (group.collapseKey.empty())
                {
                    section.header.build(context,
                                         section.stack.root(),
                                         toolLabel(font,
                                                   group.title,
                                                   title,
                                                   ToolTheme::focus,
                                                   ToolTheme::headerTextScale,
                                                   UiHorizontalAlign::Left,
                                                   0));
                }
                else
                {
                    auto desc =
                        toolButton(font, group.title, title, ToolTheme::headerTextScale, UiHorizontalAlign::Left);
                    desc.labelLayout = toolui::rect(0.025f, 0, 0.87f, 1);
                    desc.maxLines    = 0;
                    section.toggle.build(context, section.stack.root(), desc);
                }
                section.body.build(context, section.stack.root(), stack);
            }

            auto&      section  = sections[i];
            const bool expanded = !collapsed.contains(group.collapseKey);
            if (section.toggle.valid())
            {
                syncToolButton(context, section.toggle, true, group.title, true, false, ToolButtonStyle::Section);
                section.toggle.sync(context, expanded);
                section.body.setVisible(context, expanded);
            }
            auto& rows = section.rows;
            if (expanded)
            {
                while (rows.size() > group.properties.size())
                {
                    rows.back().destroy(context);
                    rows.pop_back();
                }
                while (rows.size() < group.properties.size())
                    rows.emplace_back().build(context, section.body.root(), font, group.labelWidth);
            }
            UiColor color;
            bool    hasColor = false;
            for (size_t j = 0; j < group.properties.size(); ++j)
            {
                const auto& property  = group.properties[j];
                const float displayed = expanded ? rows[j].sync(context, font, property) : property.floatValue;
                if (property.colorChannel)
                {
                    color.*(property.colorChannel->component) = displayed;
                    hasColor                                  = true;
                }
            }
            if (hasColor)
            {
                if (!section.swatch.valid())
                    section.swatch.build(context, section.toggle.root(), toolui::rect(0.40f, 0.19f, 0.48f, 0.62f));
                section.swatch.sync(context, color);
            }
            else if (section.swatch.valid())
                section.swatch.destroy(context);
        }
    }

    void ToolPropertyInspector::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
    {
        if (dialog.onEvent(context, event, commands) || event.phase != UiEventPhase::Target)
            return;
        scroll.onEvent(context, event);
        if (event.consumed)
            return;
        for (Section& section : sections)
        {
            if (section.toggle.contains(event))
            {
                section.toggle.onEvent(context, event);
                if (section.toggle.consumePressed())
                {
                    if (collapsed.erase(section.collapseKey) == 0)
                        collapsed.insert(section.collapseKey);
                    scroll.reveal(context, section.toggle.root());
                }
                return;
            }
            if (collapsed.contains(section.collapseKey))
                continue;
            for (ToolPropertyRow& row : section.rows)
                row.onEvent(context, event, commands, dialog, dialogFont);
        }
    }

    void ToolPropertyInspector::destroy(gts::ui::UiWidgetContext& context)
    {
        for (auto& section : sections)
            for (auto& row : section.rows)
                row.destroy(context);
        dialog.close(context);
        sections.clear();
        collapsed.clear();
        content.destroy(context);
        scroll.destroy(context);
    }
} // namespace gts::tools
