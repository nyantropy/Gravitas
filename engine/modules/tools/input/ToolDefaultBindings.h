#pragma once

class InputBindingRegistry;

namespace gts::input::defaults::tools
{
    inline constexpr const char* Context               = "engine.tools";
    inline constexpr const char* ToggleAction          = "engine.tools_toggle";
    inline constexpr const char* OrbitAction           = "engine.tool_camera_look";
    inline constexpr const char* PanAction             = "engine.tool_viewport_pan";
    inline constexpr const char* NavigationContext     = "engine.tools.navigation";
    inline constexpr const char* DeleteAction          = "engine.tools.delete";
    inline constexpr const char* ContextMenuAction     = "engine.tools.context_menu";
    inline constexpr const char* KeyboardMenuAction    = "engine.tools.keyboard_menu";
    inline constexpr const char* MaximizeAction        = "engine.tools.maximize";
    inline constexpr const char* NewAction             = "engine.tools.new";
    inline constexpr const char* SaveAction            = "engine.tools.save";
    inline constexpr const char* SaveAsAction          = "engine.tools.save_as";
    inline constexpr const char* CloseAction           = "engine.tools.close";
    inline constexpr const char* NextAction            = "engine.tools.next";
    inline constexpr const char* UndoAction            = "engine.tools.undo";
    inline constexpr const char* RedoAction            = "engine.tools.redo";
    inline constexpr const char* ExtendSelectionAction = "engine.tools.extend_selection";
    inline constexpr const char* RangeSelectionAction  = "engine.tools.range_selection";
    void                         install(InputBindingRegistry& registry);
} // namespace gts::input::defaults::tools
