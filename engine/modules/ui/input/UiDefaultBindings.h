#pragma once

class InputBindingRegistry;

namespace gts::input::defaults::ui
{
    inline constexpr const char* PrimaryAction = "engine.ui_primary";
    void install(InputBindingRegistry& registry);
}
