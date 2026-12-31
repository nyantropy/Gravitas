#pragma once
#include "ToolWorkspace.h"
#include <array>
#include <cstddef>
#include <filesystem>
class ECSWorld;
class UiSurfaceMetrics;
namespace gts::tools
{
    enum ToolDockIndex : size_t
    {
        LeftDock,
        RightDock,
        ProjectDock,
        DockCount
    };
    struct ToolDockSettings
    {
        static constexpr int       ProjectHeader  = 42;
        static constexpr int       ProjectCaption = 25;
        static constexpr int       ProjectRow     = 115;
        std::array<int, DockCount> pixels{300, 360, ProjectHeader + ProjectCaption + 2 * ProjectRow};
        bool                       projectOpen = true;

        void load(const std::filesystem::path& path);
        void save(const std::filesystem::path& path) const;
    };

    struct DockRange
    {
        int pixels  = 0;
        int minimum = 0;
        int maximum = 0;
    };

    struct EngineToolWorkspaceComponent
    {
        bool                             runsScene() const;
        std::array<DockRange, DockCount> docks{};

        bool          isolated        = false;
        bool          active          = false;
        ToolWorkspace activeWorkspace = ToolWorkspace::World;

        float topBarHeight          = 0.0f;
        float viewportToolbarHeight = 0.0f;
        float leftRailWidth         = 0.0f;
        float rightPaneWidth        = 0.0f;
        float bottomDockHeight      = 0.0f;
        float bottomBarHeight       = 0.0f;

        float viewportX      = 0.0f;
        float viewportY      = 0.0f;
        float viewportWidth  = 1.0f;
        float viewportHeight = 1.0f;
    };

    void publishEngineToolWorkspace(ECSWorld&               world,
                                    const UiSurfaceMetrics& metrics,
                                    bool                    active,
                                    ToolWorkspace           activeWorkspace,
                                    const ToolDockSettings& settings,
                                    bool                    leftPane,
                                    bool                    maximized);
} // namespace gts::tools
