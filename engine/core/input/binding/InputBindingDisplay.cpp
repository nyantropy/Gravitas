#include "InputBindingDisplay.h"

#include <string>

#include "InputKeyNames.h"

std::string formatInputTrigger(const InputTrigger& trigger)
{
    std::string result;
    if (has(trigger.modifiers, ModifierFlags::Ctrl))
        result += "CTRL+";
    if (has(trigger.modifiers, ModifierFlags::Shift))
        result += "SHIFT+";
    if (has(trigger.modifiers, ModifierFlags::Alt))
        result += "ALT+";
    if (has(trigger.modifiers, ModifierFlags::Super))
        result += "SUPER+";

    switch (trigger.type)
    {
    case InputTrigger::Type::Key:
        result += keyCodeToString(trigger.code);
        break;
    case InputTrigger::Type::MouseButton:
        result += "MOUSE " + std::to_string(trigger.code + 1);
        break;
    case InputTrigger::Type::GamepadButton:
        result += "PAD " + std::to_string(trigger.code);
        break;
    case InputTrigger::Type::GamepadAxis:
        result += "AXIS " + std::to_string(trigger.axisIndex);
        break;
    }

    return result;
}
