#include "InputBinding.h"

#include <cmath>

ModifierFlags operator|(ModifierFlags lhs, ModifierFlags rhs)
{
    return static_cast<ModifierFlags>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
}

ModifierFlags operator&(ModifierFlags lhs, ModifierFlags rhs)
{
    return static_cast<ModifierFlags>(static_cast<uint8_t>(lhs) & static_cast<uint8_t>(rhs));
}

ModifierFlags operator~(ModifierFlags value)
{
    return static_cast<ModifierFlags>(~static_cast<uint8_t>(value));
}

ModifierFlags& operator|=(ModifierFlags& lhs, ModifierFlags rhs)
{
    lhs = lhs | rhs;
    return lhs;
}

bool hasModifier(ModifierFlags value, ModifierFlags flag)
{
    return static_cast<uint8_t>(value & flag) != 0;
}

bool InputTrigger::operator==(const InputTrigger& other) const
{
    return type == other.type && code == other.code && modifiers == other.modifiers && axisIndex == other.axisIndex &&
           std::fabs(deadzone - other.deadzone) < 0.0001f && std::fabs(axisDirection - other.axisDirection) < 0.0001f;
}

bool InputBinding::operator==(const InputBinding& other) const
{
    return action == other.action && trigger == other.trigger && mode == other.mode && context == other.context &&
           pausePolicy == other.pausePolicy && passthrough == other.passthrough;
}
