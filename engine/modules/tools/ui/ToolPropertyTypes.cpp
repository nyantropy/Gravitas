#include "ToolPropertyTypes.h"
#include <array>
#include "ToolTheme.h"

namespace gts::tools
{
    ToolPropertyDescriptor
    colorProperty(const std::string& id, std::size_t channel, float value, float minimum, float maximum)
    {
        static constexpr std::array                      labels{"Red", "Green", "Blue", "Alpha"};
        static constexpr std::array<ToolColorChannel, 4> channels{{{&UiColor::r, ToolTheme::curveRed},
                                                                   {&UiColor::g, ToolTheme::curveGreen},
                                                                   {&UiColor::b, ToolTheme::curveBlue},
                                                                   {&UiColor::a, ToolTheme::alpha}}};
        auto property         = floatProperty(id, labels.at(channel), value, minimum, maximum, 0.01f);
        property.colorChannel = channels[channel];
        return property;
    }

    ToolCommand propertyEditCommand(const std::string& id)
    {
        ToolCommand command;
        command.type  = ToolCommandType::EditProperty;
        command.value = id;
        return command;
    }

    ToolPropertyDescriptor
    readOnlyProperty(const std::string& id, const std::string& displayName, const std::string& value)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::ReadOnlyText;
        descriptor.readOnly    = true;
        descriptor.textValue   = value;
        return descriptor;
    }

    ToolPropertyDescriptor boolProperty(const std::string& id, const std::string& displayName, bool value)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::Bool;
        descriptor.boolValue   = value;
        descriptor.command     = propertyEditCommand(id);
        return descriptor;
    }

    ToolPropertyDescriptor floatProperty(
        const std::string& id, const std::string& displayName, float value, float minValue, float maxValue, float step)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::Float;
        descriptor.floatValue  = value;
        descriptor.minFloat    = minValue;
        descriptor.maxFloat    = maxValue;
        descriptor.floatStep   = step;
        descriptor.command     = propertyEditCommand(id);
        return descriptor;
    }

    ToolPropertyDescriptor uintProperty(const std::string& id,
                                        const std::string& displayName,
                                        uint32_t           value,
                                        uint32_t           minValue,
                                        uint32_t           maxValue,
                                        uint32_t           step)
    {
        ToolPropertyDescriptor descriptor;
        descriptor.id          = id;
        descriptor.displayName = displayName;
        descriptor.kind        = ToolPropertyKind::UInt;
        descriptor.uintValue   = value;
        descriptor.minUInt     = minValue;
        descriptor.maxUInt     = maxValue;
        descriptor.uintStep    = step;
        descriptor.command     = propertyEditCommand(id);
        return descriptor;
    }

} // namespace gts::tools
