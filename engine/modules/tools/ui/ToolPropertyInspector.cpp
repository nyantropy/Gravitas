#include "ToolPropertyInspector.h"
#include <algorithm>
#include <array>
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
    void ToolPropertyRow::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const UiLayoutSpec&       layout)
    {
        gts::ui::UiPanelDesc desc;
        desc.layout = layout;
        desc.styleClass.clear();
        desc.enabled      = true;
        desc.interactable = false;
        rowPanel.build(context, parent, desc);
        toolui::setPanelPayload(context.ui,
                                context.surface,
                                rowPanel.root(),
                                ToolTheme::inspectorRowBackground,
                                ToolTheme::borderSubtle,
                                ToolTheme::panelBorderWidth,
                                {0.0f, 0.0f, 0.0f, 0.0f},
                                {},
                                ToolTheme::rowRadius);

        gts::ui::UiPanelDesc railDesc;
        railDesc.layout = toolui::rect(0.000f, 0.120f, 0.010f, 0.760f);
        railDesc.styleClass.clear();
        railDesc.enabled      = true;
        railDesc.interactable = false;
        rail.build(context, rowPanel.content(), railDesc);
        toolui::setRectPayload(context.ui, context.surface, rail.root(), ToolTheme::borderSubtle);

        name.build(
            context,
            rowPanel.content(),
            toolLabel(
                font, "", nameLayout(), ToolTheme::mutedText, ToolTheme::smallTextScale, UiHorizontalAlign::Left, 1));
        gts::ui::UiLabelDesc valueDesc = toolLabel(
            font, "", valueLayout(false), ToolTheme::text, ToolTheme::smallTextScale, UiHorizontalAlign::Right, 1);
        valueDesc.wrapMode = UiTextWrapMode::None;
        value.build(context, rowPanel.content(), valueDesc);

        std::array<ToolToolbarButtonSlot, 1> toggleSlots;
        toggleSlots[0] = {"--", toolui::rect(0.735f, 0.130f, 0.235f, 0.740f)};
        toggle.build(context, rowPanel.content(), font, toggleSlots, ToolTheme::smallTextScale);

        std::array<ToolToolbarButtonSlot, 2> stepperSlots;
        stepperSlots[0] = {"-", toolui::rect(0.735f, 0.130f, 0.105f, 0.740f)};
        stepperSlots[1] = {"+", toolui::rect(0.865f, 0.130f, 0.105f, 0.740f)};
        stepper.build(context, rowPanel.content(), font, stepperSlots, ToolTheme::smallTextScale);
    }

    void
    ToolPropertyRow::sync(gts::ui::UiWidgetContext& context, bool rowVisible, const ToolPropertyDescriptor& descriptor)
    {
        visible  = rowVisible;
        property = descriptor;

        rowPanel.setVisible(context, visible);
        rail.setVisible(context, visible);
        name.setVisible(context, visible);
        value.setVisible(context, visible);
        const bool editable = visible && property.enabled && !property.readOnly;
        const bool showToggle =
            editable && (property.kind == ToolPropertyKind::Bool || property.kind == ToolPropertyKind::Enum);
        const bool showStepper =
            editable && (property.kind == ToolPropertyKind::Float || property.kind == ToolPropertyKind::Int ||
                         property.kind == ToolPropertyKind::UInt);
        const bool showControls = showToggle || showStepper;

        if (visible)
        {
            context.ui.setLayout(context.surface, name.root(), nameLayout());
            context.ui.setLayout(context.surface, value.root(), valueLayout(showControls));
            name.setText(context, property.displayName.empty() ? property.id : property.displayName);
            value.setText(context, valueText(property));
        }

        const UiColor fill      = editable ? ToolTheme::cardBackground : ToolTheme::inspectorRowBackground;
        const UiColor railColor = editable ? ToolTheme::rowAccent : ToolTheme::borderSubtle;
        toolui::setPanelPayload(context.ui,
                                context.surface,
                                rowPanel.root(),
                                fill,
                                editable ? ToolTheme::accentMuted : ToolTheme::borderSubtle,
                                ToolTheme::panelBorderWidth,
                                {0.0f, 0.0f, 0.0f, 0.0f},
                                {},
                                ToolTheme::rowRadius);
        toolui::setRectPayload(context.ui, context.surface, rail.root(), railColor);
        toolui::setTextColor(
            context.ui, context.surface, name.root(), editable ? ToolTheme::text : ToolTheme::mutedText);
        toolui::setTextColor(
            context.ui, context.surface, value.root(), property.enabled ? ToolTheme::text : ToolTheme::disabledText);

        toggle.sync(context,
                    0,
                    showToggle,
                    property.kind == ToolPropertyKind::Bool ? (property.boolValue ? "ON" : "OFF") : "NEXT",
                    showToggle,
                    property.kind == ToolPropertyKind::Bool && property.boolValue);
        stepper.sync(context, 0, showStepper, "-", showStepper, false);
        stepper.sync(context, 1, showStepper, "+", showStepper, false);
    }

    void ToolPropertyRow::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands)
    {
        toggle.onEvent(context, event);
        stepper.onEvent(context, event);

        const bool togglePressed    = toggle.consumePressed(0);
        const bool decrementPressed = stepper.consumePressed(0);
        const bool incrementPressed = stepper.consumePressed(1);

        if (!visible || !property.enabled || property.readOnly)
            return;

        if (togglePressed)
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

        if (decrementPressed)
            emitStepped(commands, -1);
        if (incrementPressed)
            emitStepped(commands, 1);
    }

    void ToolPropertyRow::destroy(gts::ui::UiWidgetContext& context)
    {
        name.destroy(context);
        value.destroy(context);
        toggle.destroy(context);
        stepper.destroy(context);
        rail.destroy(context);
        rowPanel.destroy(context);
    }

    UiLayoutSpec ToolPropertyRow::nameLayout()
    {
        return toolui::rect(0.035f, 0.160f, 0.345f, 0.680f);
    }

    UiLayoutSpec ToolPropertyRow::valueLayout(bool hasControls)
    {
        return hasControls ? toolui::rect(0.405f, 0.160f, 0.300f, 0.680f)
                           : toolui::rect(0.405f, 0.160f, 0.555f, 0.680f);
    }

    std::string ToolPropertyRow::valueText(const ToolPropertyDescriptor& descriptor)
    {
        switch (descriptor.kind)
        {
        case ToolPropertyKind::Label:
        case ToolPropertyKind::ReadOnlyText:
            return toolui::compact(descriptor.textValue, 56);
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

            ToolCommand command = baseCommand();
            command.floatValue  = nextValue;
            commands.push(command);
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
            if (nextValue == property.uintValue)
                return;

            ToolCommand command = baseCommand();
            command.uintValue   = nextValue;
            command.intValue = static_cast<int32_t>(std::min<uint32_t>(nextValue, std::numeric_limits<int32_t>::max()));
            commands.push(command);
            return;
        }
        default:
            return;
        }
    }
} // namespace gts::tools
