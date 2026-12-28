#include "EngineToolWorkspaceComponent.h"
#include "ECSWorld.h"
#include "RenderViewportRequestComponent.h"
#include "UiSurfaceMetrics.h"

#include <algorithm>

namespace gts::tools
{

    void publishEngineToolWorkspace(ECSWorld&               world,
                                    const UiSurfaceMetrics& metrics,
                                    bool                    active,
                                    ToolWorkspace           activeWorkspace,
                                    bool                    dialoguePreview)
    {
        EngineToolWorkspaceComponent workspace;
        workspace.active          = active;
        workspace.activeWorkspace = activeWorkspace;

        auto sceneViewport = metrics.output();
        if (active)
        {
            const int  width                 = metrics.pixelWidth();
            const int  height                = metrics.pixelHeight();
            const bool worldWorkspace        = activeWorkspace == ToolWorkspace::World;
            const int  topBarPixels          = std::clamp(40, 28, std::max(28, height / 12));
            const int  viewportToolbarPixels = std::clamp(44, 34, std::max(34, height / 13));
            const int  leftRailPixels        = std::clamp(300, 220, std::max(220, width / 3));
            const int  rightPanePixels       = worldWorkspace ? 0 : std::clamp(360, 280, std::max(280, width / 3));
            const int  bottomBarPixels       = worldWorkspace ? 0 : std::clamp(28, 22, std::max(22, height / 16));

            workspace.topBarHeight          = metrics.normalizedHeight(topBarPixels);
            workspace.viewportToolbarHeight = metrics.normalizedHeight(viewportToolbarPixels);
            workspace.leftRailWidth         = metrics.normalizedWidth(leftRailPixels);
            workspace.rightPaneWidth        = metrics.normalizedWidth(rightPanePixels);
            workspace.bottomBarHeight       = metrics.normalizedHeight(bottomBarPixels);

            // Dialogue uses one clipped 2D workspace below the tabs, with its own browser and controls.
            if (activeWorkspace == ToolWorkspace::Dialogue)
            {
                workspace.viewportToolbarHeight = 0;
                workspace.leftRailWidth         = 0;
                workspace.rightPaneWidth        = 0;
                workspace.bottomBarHeight       = 0;
            }

            workspace.viewportX     = workspace.leftRailWidth;
            workspace.viewportY     = workspace.topBarHeight + workspace.viewportToolbarHeight;
            workspace.viewportWidth = std::max(0.05f, 1.0f - workspace.viewportX - workspace.rightPaneWidth);
            workspace.viewportHeight =
                std::max(0.05f, 1.0f - workspace.viewportY - workspace.bottomDockHeight - workspace.bottomBarHeight);

            // Particle and asset workspaces do not expose WorldViewportPane. The
            // runtime scene viewport remains a stable render context behind opaque
            // tool panes; the visible center is owned by each workspace preview.
            // World now exposes the scene directly, with no UI pane over the viewport.
            sceneViewport =
                metrics
                    .toWindowPixels(
                        {workspace.viewportX, workspace.viewportY, workspace.viewportWidth, workspace.viewportHeight})
                    .clampedTo(metrics.output().width, metrics.output().height);
        }
        auto& storedWorkspace        = world.hasAny<EngineToolWorkspaceComponent>()
                                           ? world.getSingleton<EngineToolWorkspaceComponent>()
                                           : world.createSingleton<EngineToolWorkspaceComponent>();
        storedWorkspace              = workspace;
        auto& renderViewport         = world.hasAny<RenderViewportRequestComponent>()
                                           ? world.getSingleton<RenderViewportRequestComponent>()
                                           : world.createSingleton<RenderViewportRequestComponent>();
        renderViewport.bounds        = dialoguePreview ? metrics.output() : sceneViewport;
        renderViewport.sceneBackdrop = active && dialoguePreview;
        renderViewport.sceneVisible  = !active || activeWorkspace == ToolWorkspace::World;
    }

} // namespace gts::tools
