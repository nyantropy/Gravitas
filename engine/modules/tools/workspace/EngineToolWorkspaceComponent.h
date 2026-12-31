#pragma once
#include "ToolWorkspace.h"
class ECSWorld;
class UiSurfaceMetrics;
namespace gts::tools
{
    struct EngineToolWorkspaceComponent
    {
        bool runsScene() const;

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
                                    ToolWorkspace           activeWorkspace);
} // namespace gts::tools
