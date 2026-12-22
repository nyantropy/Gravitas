#include "ToolPropertyInspector.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>
#include "EngineToolUiHelpers.h"
#include "ToolPaneWidgets.h"
#include "ToolPropertyTypes.h"
#include "ToolStringUtils.h"
#include "ToolTheme.h"
#include "UiWidget.h"

namespace gts::tools
{
    static constexpr float PropertyRowHeight = 34.0f;

    void ToolPropertyRow::build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font)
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

        auto layout                          = toolui::rect(0, 0, 0.46f, 1);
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

    void
    ToolPropertyRow::sync(gts::ui::UiWidgetContext& context, BitmapFont* font, const ToolPropertyDescriptor& descriptor)
    {
        property = descriptor;
        const bool editable = property.enabled && !property.readOnly;
        const bool showToggle =
            editable && (property.kind == ToolPropertyKind::Bool || property.kind == ToolPropertyKind::Enum);
        const bool showStepper =
            editable && (property.kind == ToolPropertyKind::Float || property.kind == ToolPropertyKind::Int ||
                         property.kind == ToolPropertyKind::UInt);
        const bool boolean = property.kind == ToolPropertyKind::Bool;
        std::string caption = property.displayName.empty() ? property.id : property.displayName;

        float displayed = property.floatValue;
        if (editable && property.kind == ToolPropertyKind::Float && property.showSlider)
        {
            if (!slider.valid())
            {
                gts::ui::UiSliderDesc desc;
                desc.layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 22.0f};
                desc.accessibilityName                  = caption;
                desc.trackColor                         = ToolTheme::border;
                desc.fillColor                          = ToolTheme::accent;
                desc.thumbColor                         = ToolTheme::focus;
                desc.focusColor                         = ToolTheme::text;
                slider.build(context, rowPanel.root(), desc);
            }
            displayed =
                slider.sync(context, property.floatValue, property.minFloat, property.maxFloat, property.floatStep);
        }
        else if (slider.valid())
            slider.destroy(context);

        const bool showNumber =
            editable && (property.kind == ToolPropertyKind::Float || property.kind == ToolPropertyKind::UInt);
        if (showNumber)
        {
            if (!number.valid())
            {
                auto desc = toolButton(font, "", toolui::rect(0.465f, 0.08f, 0.255f, 0.84f), ToolTheme::bodyTextScale);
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
                caption += "\n" + toolui::fixed(property.minFloat) + " to " + toolui::fixed(property.maxFloat);
            const auto& state = context.document.findNode(number.root())->state;
            const auto  fill  = number.editing() ? ToolTheme::inputActive
                                : state.hovered  ? ToolTheme::inputHover
                                                 : ToolTheme::inputBackground;
            const auto border = invalid ? ToolTheme::error : state.focused ? ToolTheme::focus : ToolTheme::borderSubtle;
            toolui::setPanelPayload(context.ui,
                                    context.surface,
                                    number.root(),
                                    fill,
                                    border,
                                    state.focused ? DefaultEditorTheme.borders.focusWidth : ToolTheme::panelBorderWidth,
                                    {},
                                    {},
                                    ToolTheme::controlRadius);
        }
        else if (number.valid())
            number.destroy(context);

        name.setText(context, caption);
        const bool showValue = !showNumber && (!showToggle || !boolean);
        value.setVisible(context, showValue);
        if (showValue)
        {
            auto layout                        = toolui::rect(0.47f, 0, showToggle || showStepper ? 0.235f : 0.51f, 1);
            layout.constraints.preferredHeight = {UiLayoutUnit::Content, 0};
            layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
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
                           boolean ? (property.boolValue ? "On" : "Off") : "Next",
                           showToggle,
                           boolean && property.boolValue);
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
    }

    void ToolPropertyRow::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
    {
        if (property.readOnly || !property.enabled || !rowPanel.contains(event))
            return;

        if (slider.valid() && slider.contains(event))
        {
            slider.onEvent(context, event);
            if (const auto committed = slider.consumeCommittedValue())
                commitFloat(commands, *committed);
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
            if (property.kind == ToolPropertyKind::Bool)
            {
                ToolCommand command = baseCommand();
                command.boolValue   = !property.boolValue;
                commands.push(command);
            }
            else if (property.kind == ToolPropertyKind::Enum && !property.enumValues.empty())
            {

                size_t index = 0;
                for (size_t i = 0; i < property.enumValues.size(); ++i)
                {
                    if (property.enumValues[i].value == property.intValue)
                    {
                        index = (i + 1) % property.enumValues.size();
                        break;
                    }
                }

                ToolCommand command = baseCommand();
                command.intValue    = property.enumValues[index].value;
                command.uintValue   = static_cast<uint32_t>(std::max(0, command.intValue));
                commands.push(command);
            }
        }

        if (decrement.consumePressed())
            emitStepped(commands, -1);
        if (increment.consumePressed())
            emitStepped(commands, 1);
    }

    void ToolPropertyRow::destroy(gts::ui::UiWidgetContext& context)
    {
        name.destroy(context);
        value.destroy(context);
        if (number.valid())
            number.destroy(context);
        if (slider.valid())
            slider.destroy(context);
        toggle.destroy(context);
        decrement.destroy(context);
        increment.destroy(context);
        rowPanel.destroy(context);
    }

    std::string ToolPropertyRow::valueText(const ToolPropertyDescriptor& descriptor)
    {
        switch (descriptor.kind)
        {
        case ToolPropertyKind::Label:
        case ToolPropertyKind::ReadOnlyText:
            return descriptor.textValue;
        case ToolPropertyKind::Bool:
            return descriptor.boolValue ? "true" : "false";
        case ToolPropertyKind::Float:
            return toolui::fixed(descriptor.floatValue);
        case ToolPropertyKind::Int:
            return std::to_string(descriptor.intValue);
        case ToolPropertyKind::UInt:
            return std::to_string(descriptor.uintValue);
        case ToolPropertyKind::Enum:
            for (const ToolPropertyEnumValue& option : descriptor.enumValues)
            {
                if (option.value == descriptor.intValue)
                    return option.label.empty() ? option.id : option.label;
            }
            return std::to_string(descriptor.intValue);
        }
        return {};
    }

    ToolCommand ToolPropertyRow::baseCommand() const
    {
        ToolCommand command = property.command;
        if (command.value.empty())
            command.value = property.id;
        return command;
    }

    void ToolPropertyRow::commitFloat(ToolCommandQueue& commands, float value) const
    {
        if (value == property.floatValue)
            return;
        ToolCommand command = baseCommand();
        command.floatValue  = value;
        commands.push(command);
    }

    void ToolPropertyRow::commitUnsigned(ToolCommandQueue& commands, uint32_t value) const
    {
        if (value == property.uintValue)
            return;
        ToolCommand command = baseCommand();
        command.uintValue   = value;
        command.intValue    = static_cast<int32_t>(std::min<uint32_t>(value, std::numeric_limits<int32_t>::max()));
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
                property.floatValue + step * static_cast<float>(direction), property.minFloat, property.maxFloat);
            if (std::fabs(nextValue - property.floatValue) <= 0.0001f)
                return;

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
                                     const std::vector<ToolPropertySection>& properties)
    {
        while (sections.size() > properties.size())
        {
            sections.back().stack.destroy(context);
            sections.pop_back();
        }

        for (size_t i = 0; i < properties.size(); ++i)
        {
            const auto& group = properties[i];
            if (i == sections.size())
            {
                auto&                section = sections.emplace_back();
                gts::ui::UiStackDesc stack;
                stack.layout.stackGapPixels = DefaultEditorTheme.spacing.rowGapPixels;
                section.stack.build(context, content.root(), stack);
                UiLayoutSpec title;
                title.constraints.minHeight = {UiLayoutUnit::Pixels, 42.0f};
                section.header.build(
                    context,
                    section.stack.root(),
                    toolLabel(
                        font, "", title, ToolTheme::focus, ToolTheme::headerTextScale, UiHorizontalAlign::Left, 0));
            }

            auto& section = sections[i];
            if (section.title != group.title)
            {
                section.title = group.title;
                section.header.setText(context, group.title);
                scroll.setContentOffset(context, {});
            }
            auto& rows = section.rows;
            while (rows.size() > group.properties.size())
            {
                rows.back().destroy(context);
                rows.pop_back();
            }
            while (rows.size() < group.properties.size())
                rows.emplace_back().build(context, section.stack.root(), font);
            for (size_t j = 0; j < rows.size(); ++j)
                rows[j].sync(context, font, group.properties[j]);
        }
    }

    void ToolPropertyInspector::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
    {
        if (!scroll.contains(event))
            return;
        scroll.onEvent(context, event);
        if (event.consumed)
            return;
        for (Section& section : sections)
            for (ToolPropertyRow& row : section.rows)
                row.onEvent(context, event, commands);
    }

    void ToolPropertyInspector::destroy(gts::ui::UiWidgetContext& context)
    {
        sections.clear();
        content.destroy(context);
        scroll.destroy(context);
    }
} // namespace gts::tools
