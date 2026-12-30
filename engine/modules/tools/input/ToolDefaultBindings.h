#pragma once

class InputBindingRegistry;

namespace gts::input::defaults::tools
{
    inline constexpr const char* Context           = "engine.tools";
    inline constexpr const char* ToggleAction      = "engine.tools_toggle";
    inline constexpr const char* OrbitAction       = "engine.tool_camera_look";
    inline constexpr const char* PanAction         = "engine.tool_viewport_pan";
    inline constexpr const char* NavigationContext = "engine.tools.navigation";
    inline constexpr const char* DeleteAction      = "engine.tools.delete";
    inline constexpr const char* ContextMenuAction  = "engine.tools.context_menu";
    inline constexpr const char* KeyboardMenuAction = "engine.tools.keyboard_menu";
    void install(InputBindingRegistry& registry);
}
