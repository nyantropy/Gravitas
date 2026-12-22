#include "EngineToolWorkspaceComponent.h"
#include "ECSWorld.h"
#include "RenderViewportComponent.h"
#include <algorithm>
#include <cmath>
namespace gts::tools
{

    EngineToolWorkspaceComponent& publishEngineToolWorkspace(
        ECSWorld& world, int windowWidth, int windowHeight, bool active, ToolWorkspace activeWorkspace)
    {
        EngineToolWorkspaceComponent workspace;
        workspace.active = active;

        const int safeWidth  = std::max(1, windowWidth);
        const int safeHeight = std::max(1, windowHeight);

        if (!active)
        {
            workspace.viewportX      = 0.0f;
            workspace.viewportY      = 0.0f;
            workspace.viewportWidth  = 1.0f;
            workspace.viewportHeight = 1.0f;
            workspace.sceneViewport  = RenderViewportRect::full(safeWidth, safeHeight);
        }
        else
        {

            const bool particleWorkspace     = activeWorkspace == ToolWorkspace::Particles;
            const bool worldWorkspace        = activeWorkspace == ToolWorkspace::World;
            const int  topBarPixels          = std::clamp(40, 28, std::max(28, safeHeight / 12));
            const int  viewportToolbarPixels = std::clamp(44, 34, std::max(34, safeHeight / 13));
            const int  leftRailPixels    = std::clamp(particleWorkspace ? 320 : 300, 220, std::max(220, safeWidth / 3));
            const int  rightPanePixels =
                worldWorkspace ? 0 : std::clamp(particleWorkspace ? 380 : 340, 280, std::max(280, safeWidth / 3));
            const int  paneGapPixels     = worldWorkspace ? 0 : std::clamp(10, 6, std::max(6, safeWidth / 220));
            const int  verticalGapPixels = worldWorkspace ? 0 : std::clamp(8, 5, std::max(5, safeHeight / 160));
            const int  bottomDockPixels  = 0;
            const int  bottomBarPixels   = worldWorkspace ? 0 : std::clamp(28, 22, std::max(22, safeHeight / 16));

            workspace.topBarHeight = static_cast<float>(topBarPixels) / static_cast<float>(safeHeight);
            workspace.viewportToolbarHeight =
                static_cast<float>(viewportToolbarPixels) / static_cast<float>(safeHeight);
            workspace.leftRailWidth    = static_cast<float>(leftRailPixels) / static_cast<float>(safeWidth);
            workspace.rightPaneWidth   = static_cast<float>(rightPanePixels) / static_cast<float>(safeWidth);
            workspace.bottomDockHeight = static_cast<float>(bottomDockPixels) / static_cast<float>(safeHeight);
            workspace.bottomBarHeight  = static_cast<float>(bottomBarPixels) / static_cast<float>(safeHeight);

            const float paneGapX = static_cast<float>(paneGapPixels) / static_cast<float>(safeWidth);
            const float paneGapY = static_cast<float>(verticalGapPixels) / static_cast<float>(safeHeight);

            workspace.viewportX      = workspace.leftRailWidth + paneGapX;
            workspace.viewportY      = workspace.topBarHeight + workspace.viewportToolbarHeight + paneGapY;
            const float rightInset   = rightPanePixels > 0 ? workspace.rightPaneWidth + paneGapX : 0.0f;
            workspace.viewportWidth  = std::max(0.05f, 1.0f - workspace.viewportX - rightInset);
            workspace.viewportHeight = std::max(
                0.05f, 1.0f - workspace.viewportY - workspace.bottomDockHeight - workspace.bottomBarHeight - paneGapY);

            // Particle and asset workspaces do not expose WorldViewportPane. The
            // runtime scene viewport remains a stable render context behind opaque
            // tool panes; the visible center is owned by each workspace preview.
            // World now exposes the scene directly, with no UI pane over the viewport.
            workspace.sceneViewport =
                RenderViewportRect{
                    static_cast<int>(std::round(workspace.viewportX * static_cast<float>(safeWidth))),
                    static_cast<int>(std::round(workspace.viewportY * static_cast<float>(safeHeight))),
                    static_cast<int>(std::round(workspace.viewportWidth * static_cast<float>(safeWidth))),
                    static_cast<int>(std::round(workspace.viewportHeight * static_cast<float>(safeHeight)))}
                    .clampedTo(safeWidth, safeHeight);
        }
        auto& storedWorkspace        = world.hasAny<EngineToolWorkspaceComponent>()
                                           ? world.getSingleton<EngineToolWorkspaceComponent>()
                                           : world.createSingleton<EngineToolWorkspaceComponent>();
        storedWorkspace              = workspace;
        auto& renderViewport         = world.hasAny<RenderViewportComponent>()
                                           ? world.getSingleton<RenderViewportComponent>()
                                           : world.createSingleton<RenderViewportComponent>();
        renderViewport.sceneViewport = workspace.sceneViewport;
        return storedWorkspace;
    }

} // namespace gts::tools
