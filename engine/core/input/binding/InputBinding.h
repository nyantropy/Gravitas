#pragma once

#include <array>
#include "types/EnumName.h"

#include <cstdint>
#include <string>

enum class ModifierFlags : uint8_t
{
    None  = 0,
    Shift = 1 << 0,
    Ctrl  = 1 << 1,
    Alt   = 1 << 2,
    Super = 1 << 3
};

inline constexpr std::array modifierFlagNames{gts::EnumName{ModifierFlags::Shift, "shift"},
                                              gts::EnumName{ModifierFlags::Ctrl, "ctrl"},
                                              gts::EnumName{ModifierFlags::Alt, "alt"},
                                              gts::EnumName{ModifierFlags::Super, "super"}};

ModifierFlags operator|(ModifierFlags lhs, ModifierFlags rhs);

ModifierFlags operator&(ModifierFlags lhs, ModifierFlags rhs);

ModifierFlags operator~(ModifierFlags value);

ModifierFlags& operator|=(ModifierFlags& lhs, ModifierFlags rhs);

bool hasModifier(ModifierFlags value, ModifierFlags flag);

enum class ActivationMode : uint8_t
{
    Pressed,
    Released,
    Held,
    Repeated
};

inline constexpr std::array activationModeNames{gts::EnumName{ActivationMode::Pressed, "pressed"},
                                                gts::EnumName{ActivationMode::Released, "released"},
                                                gts::EnumName{ActivationMode::Held, "held"},
                                                gts::EnumName{ActivationMode::Repeated, "repeated"}};

enum class PausePolicy : uint8_t
{
    Gameplay,
    AlwaysActive
};

inline constexpr std::array pausePolicyNames{gts::EnumName{PausePolicy::Gameplay, "gameplay"},
                                             gts::EnumName{PausePolicy::AlwaysActive, "always_active"}};

struct InputTrigger
{
    enum class Type : uint8_t
    {
        Key,
        MouseButton,
        GamepadButton,
        GamepadAxis
    };

    Type          type          = Type::Key;
    int           code          = 0;
    ModifierFlags modifiers     = ModifierFlags::None;
    int           axisIndex     = -1;
    float         deadzone      = 0.15f;
    float         axisDirection = 1.0f;

    bool operator==(const InputTrigger& other) const;
};

inline constexpr std::array inputTriggerTypeNames{gts::EnumName{InputTrigger::Type::Key, "key"},
                                                  gts::EnumName{InputTrigger::Type::MouseButton, "mouse_button"},
                                                  gts::EnumName{InputTrigger::Type::GamepadButton, "gamepad_button"},
                                                  gts::EnumName{InputTrigger::Type::GamepadAxis, "gamepad_axis"}};

struct InputBinding
{
    std::string    action;
    InputTrigger   trigger;
    ActivationMode mode        = ActivationMode::Pressed;
    std::string    context     = "";
    PausePolicy    pausePolicy = PausePolicy::Gameplay;
    bool           passthrough = false;

    bool operator==(const InputBinding& other) const;
};
