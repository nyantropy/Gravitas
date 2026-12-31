#include "EngineToolWorkspaceComponent.h"
#include "ECSWorld.h"
#include "RenderViewportRequestComponent.h"
#include "UiSurfaceMetrics.h"

#include <algorithm>
#include "GtsJsonParser.h"
#include <stdexcept>

namespace gts::tools
{

    void ToolDockSettings::load(const std::filesystem::path& path)
    {
        if (path.empty() || !std::filesystem::exists(path))
            return;
        const auto json = GtsJsonParser::loadFile(path);
        if (json.requireInt32("version") != 1)
            throw std::runtime_error("Unsupported editor layout version, expected 1");
        *this = {{json.requireInt32("left", {.minimum = 1}),
                  json.requireInt32("right", {.minimum = 1}),
                  json.requireInt32("project", {.minimum = 1})},
                 json.requireBool("open")};
    }

    void ToolDockSettings::save(const std::filesystem::path& path) const
    {
        if (path.empty())
            return;
        if (!path.parent_path().empty())
            std::filesystem::create_directories(path.parent_path());
        GtsJsonParser::replaceFile(path,
                                   GtsJsonValue::Object{{"version", 1},
                                                        {"left", pixels[LeftDock]},
                                                        {"right", pixels[RightDock]},
                                                        {"project", pixels[ProjectDock]},
                                                        {"open", projectOpen}});
    }

    bool EngineToolWorkspaceComponent::runsScene() const
    {
        return !active || activeWorkspace == ToolWorkspace::World;
    }

    void publishEngineToolWorkspace(ECSWorld&               world,
                                    const UiSurfaceMetrics& metrics,
                                    bool                    active,
                                    ToolWorkspace           activeWorkspace,
                                    const ToolDockSettings& settings,
                                    bool                    leftPane,
                                    bool                    maximized)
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
            const int  bottomBarPixels       = worldWorkspace ? 0 : std::clamp(height / 16, 22, 28);
            workspace.topBarHeight           = metrics.normalizedHeight(topBarPixels);
            // Dialogue uses one clipped 2D workspace below the tabs, with its own browser and controls.
            if (activeWorkspace != ToolWorkspace::Dialogue)
            {
                workspace.viewportToolbarHeight = metrics.normalizedHeight(viewportToolbarPixels);
                workspace.bottomBarHeight       = metrics.normalizedHeight(bottomBarPixels);
                if (!maximized)
                {
                    const int available = width - std::min(360, width / 3);
                    const int leftMin   = leftPane ? std::min(260, available * 2 / 5) : 0;
                    const int rightMin  = std::min(300, available / 2);
                    const int left =
                        leftPane ? std::clamp(settings.pixels[LeftDock], leftMin, available - rightMin) : 0;
                    const int right     = std::clamp(settings.pixels[RightDock], rightMin, available - left);
                    const int room      = std::max(0, height - topBarPixels - viewportToolbarPixels - bottomBarPixels);
                    const int bottomMax = room - std::min(290, room * 2 / 3);
                    const int bottomMin = std::min(164, bottomMax);
                    const int bottom    = settings.projectOpen
                                              ? std::clamp(settings.pixels[ProjectDock], bottomMin, bottomMax)
                                              : std::min(ToolDockSettings::ProjectHeader, room);
                    workspace.docks[LeftDock]    = {left, leftMin, available - right};
                    workspace.docks[RightDock]   = {right, rightMin, available - left};
                    workspace.docks[ProjectDock] = {bottom, bottomMin, bottomMax};
                    workspace.leftRailWidth      = metrics.normalizedWidth(left);
                    workspace.rightPaneWidth     = metrics.normalizedWidth(right);
                    workspace.bottomDockHeight   = metrics.normalizedHeight(bottom);
                }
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
        auto& storedWorkspace       = world.hasAny<EngineToolWorkspaceComponent>()
                                          ? world.getSingleton<EngineToolWorkspaceComponent>()
                                          : world.createSingleton<EngineToolWorkspaceComponent>();
        storedWorkspace             = workspace;
        auto& renderViewport        = world.hasAny<RenderViewportRequestComponent>()
                                          ? world.getSingleton<RenderViewportRequestComponent>()
                                          : world.createSingleton<RenderViewportRequestComponent>();
        renderViewport.bounds       = sceneViewport;
        renderViewport.sceneVisible = workspace.runsScene();
    }

} // namespace gts::tools
