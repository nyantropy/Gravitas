#include "InputKeyNames.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

#include "GtsKey.h"
#include "types/EnumName.h"

namespace
{
    constexpr std::array keyNames{gts::EnumName{GtsKey::A, "A"},
                                  gts::EnumName{GtsKey::B, "B"},
                                  gts::EnumName{GtsKey::C, "C"},
                                  gts::EnumName{GtsKey::D, "D"},
                                  gts::EnumName{GtsKey::E, "E"},
                                  gts::EnumName{GtsKey::F, "F"},
                                  gts::EnumName{GtsKey::G, "G"},
                                  gts::EnumName{GtsKey::H, "H"},
                                  gts::EnumName{GtsKey::I, "I"},
                                  gts::EnumName{GtsKey::J, "J"},
                                  gts::EnumName{GtsKey::K, "K"},
                                  gts::EnumName{GtsKey::L, "L"},
                                  gts::EnumName{GtsKey::M, "M"},
                                  gts::EnumName{GtsKey::N, "N"},
                                  gts::EnumName{GtsKey::O, "O"},
                                  gts::EnumName{GtsKey::P, "P"},
                                  gts::EnumName{GtsKey::Q, "Q"},
                                  gts::EnumName{GtsKey::R, "R"},
                                  gts::EnumName{GtsKey::S, "S"},
                                  gts::EnumName{GtsKey::T, "T"},
                                  gts::EnumName{GtsKey::U, "U"},
                                  gts::EnumName{GtsKey::V, "V"},
                                  gts::EnumName{GtsKey::W, "W"},
                                  gts::EnumName{GtsKey::X, "X"},
                                  gts::EnumName{GtsKey::Y, "Y"},
                                  gts::EnumName{GtsKey::Z, "Z"},
                                  gts::EnumName{GtsKey::Digit0, "0"},
                                  gts::EnumName{GtsKey::Digit1, "1"},
                                  gts::EnumName{GtsKey::Digit2, "2"},
                                  gts::EnumName{GtsKey::Digit3, "3"},
                                  gts::EnumName{GtsKey::Digit4, "4"},
                                  gts::EnumName{GtsKey::Digit5, "5"},
                                  gts::EnumName{GtsKey::Digit6, "6"},
                                  gts::EnumName{GtsKey::Digit7, "7"},
                                  gts::EnumName{GtsKey::Digit8, "8"},
                                  gts::EnumName{GtsKey::Digit9, "9"},
                                  gts::EnumName{GtsKey::Space, "SPACE"},
                                  gts::EnumName{GtsKey::Enter, "ENTER"},
                                  gts::EnumName{GtsKey::Escape, "ESCAPE"},
                                  gts::EnumName{GtsKey::Backspace, "BACKSPACE"},
                                  gts::EnumName{GtsKey::Tab, "TAB"},
                                  gts::EnumName{GtsKey::Home, "HOME"},
                                  gts::EnumName{GtsKey::End, "END"},
                                  gts::EnumName{GtsKey::Delete, "DELETE"},
                                  gts::EnumName{GtsKey::ArrowUp, "UP"},
                                  gts::EnumName{GtsKey::ArrowDown, "DOWN"},
                                  gts::EnumName{GtsKey::ArrowLeft, "LEFT"},
                                  gts::EnumName{GtsKey::ArrowRight, "RIGHT"},
                                  gts::EnumName{GtsKey::LeftShift, "LEFT_SHIFT"},
                                  gts::EnumName{GtsKey::RightShift, "RIGHT_SHIFT"},
                                  gts::EnumName{GtsKey::LeftCtrl, "LEFT_CONTROL"},
                                  gts::EnumName{GtsKey::RightCtrl, "RIGHT_CONTROL"},
                                  gts::EnumName{GtsKey::LeftAlt, "LEFT_ALT"},
                                  gts::EnumName{GtsKey::RightAlt, "RIGHT_ALT"},
                                  gts::EnumName{GtsKey::LeftSuper, "LEFT_SUPER"},
                                  gts::EnumName{GtsKey::RightSuper, "RIGHT_SUPER"},
                                  gts::EnumName{GtsKey::F1, "F1"},
                                  gts::EnumName{GtsKey::F2, "F2"},
                                  gts::EnumName{GtsKey::F3, "F3"},
                                  gts::EnumName{GtsKey::F4, "F4"},
                                  gts::EnumName{GtsKey::F5, "F5"},
                                  gts::EnumName{GtsKey::F6, "F6"},
                                  gts::EnumName{GtsKey::F7, "F7"},
                                  gts::EnumName{GtsKey::F8, "F8"},
                                  gts::EnumName{GtsKey::F9, "F9"},
                                  gts::EnumName{GtsKey::F10, "F10"},
                                  gts::EnumName{GtsKey::F11, "F11"},
                                  gts::EnumName{GtsKey::F12, "F12"}};
}

std::string keyCodeToString(int keyCode)
{
    return std::string(gts::enumName(keyNames, static_cast<GtsKey>(keyCode)).value_or("UNKNOWN"));
}

std::optional<int> stringToKeyCode(const std::string& name)
{
    std::string upper = name;
    std::transform(upper.begin(),
                   upper.end(),
                   upper.begin(),
                   [](unsigned char ch)
                   {
                       return static_cast<char>(std::toupper(ch));
                   });

    const auto key = gts::enumValue(keyNames, upper);
    if (!key)
        return std::nullopt;
    return static_cast<int>(*key);
}
