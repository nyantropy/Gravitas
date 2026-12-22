#include "EngineToolRuntime.h"
#include "RenderingControllerContext.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>

#include "DebugDrawPrimitives.h"
#include "DebugDrawSettingsComponent.h"
#include "ECSControllerSystem.h"
#include "DebugDrawSystem.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineGizmoStateComponent.h"
#include "EngineGizmoSystem.h"
#include "EngineToolCameraSystem.h"
#include "EngineToolDebugDrawSystem.h"
#include "EngineToolSelectionHighlightSystem.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolShellSystem.h"
#include "EngineToolStateComponent.h"
#include "EngineToolWorldPickerSystem.h"
#include "EngineToolWorkspaceComponent.h"
#include "ToolLaunchPreset.h"
#include "IEngineModule.h"
#include "../input/ToolDefaultBindings.h"

namespace gts::tools
{
    class EngineToolRuntime::Impl
    {
        public:
        explicit Impl(ToolExecutionInputs inExecution)
            : execution(std::move(inExecution)), shellSystem(execution.preview)
        {
            resetSceneSystems();
        }

        void prepare(const EcsControllerContext& ctx)
        {
            const std::string sceneName = ctx.activeSceneName == nullptr ? "" : *ctx.activeSceneName;
            if (sceneName != activeSceneName || !ctx.world.hasAny<EngineToolStateComponent>())
            {
                activeSceneName = sceneName;

                persistentToolState.selectedEntity  = invalidToolEntity();
                persistentToolState.hoveredEntity   = invalidToolEntity();
                persistentToolState.selectionSource = EngineToolSelectionSource::None;

                persistentToolState.status.clear();

                persistentGizmoState.hoveredAxis  = EngineGizmoAxis::None;
                persistentGizmoState.activeAxis   = EngineGizmoAxis::None;
                persistentGizmoState.activeEntity = invalidToolEntity();
                persistentGizmoState.completedEntity = invalidToolEntity();

                persistentDebugDrawSettings.showCameras = false;

                resetSceneSystems();
            }

            if (startupOptionsPending)
            {
                if (startupOptions.hasVisible)
                {
                    persistentToolState.visible = startupOptions.visible;
                    persistentToolState.status.clear();
                }

                if (startupOptions.hasVisualEvaluation && startupOptions.visualEvaluation)
                {
                    persistentToolState.selectedEntity  = invalidToolEntity();
                    persistentToolState.hoveredEntity   = invalidToolEntity();
                    persistentToolState.selectionSource = EngineToolSelectionSource::None;

                    persistentGizmoState         = EngineGizmoStateComponent{};
                    persistentGizmoState.enabled = false;
                    persistentGizmoStateReady    = true;

                    persistentDebugDrawSettings                = gts::debugdraw::DebugDrawSettingsComponent{};
                    persistentDebugDrawSettings.enabled        = false;
                    persistentDebugDrawSettings.selectedBounds = false;
                    persistentDebugDrawSettings.allBounds      = false;
                    persistentDebugDrawSettings.transformAxes  = false;
                    persistentDebugDrawSettings.cameraFrustum  = false;
                    persistentDebugDrawSettings.pickRay        = false;
                    persistentDebugDrawReady                   = true;
                }

                if (startupOptions.hasGizmos)
                {
                    if (!persistentGizmoStateReady)
                        persistentGizmoState = EngineGizmoStateComponent{};
                    persistentGizmoState.enabled = startupOptions.gizmosEnabled;
                    persistentGizmoStateReady    = true;
                }

                if (startupOptions.hasDebugDraw)
                {
                    if (!persistentDebugDrawReady)
                        persistentDebugDrawSettings = gts::debugdraw::DebugDrawSettingsComponent{};
                    persistentDebugDrawSettings.enabled = startupOptions.debugDrawEnabled;
                    if (!startupOptions.debugDrawEnabled)
                    {
                        persistentDebugDrawSettings.selectedBounds = false;
                        persistentDebugDrawSettings.allBounds      = false;
                        persistentDebugDrawSettings.transformAxes  = false;
                        persistentDebugDrawSettings.cameraFrustum  = false;
                        persistentDebugDrawSettings.pickRay        = false;
                    }
                    persistentDebugDrawReady = true;
                }

                const std::string shellStatus = shellSystem.applyStartupOptions(startupOptions);
                if (!shellStatus.empty())
                    persistentToolState.status = shellStatus;

                startupOptionsPending = false;
            }
            {
                ECSWorld& world = ctx.world;

                EngineToolStateComponent& toolState =
                    (world.hasAny<EngineToolStateComponent>() ? world.getSingleton<EngineToolStateComponent>()
                                                              : world.createSingleton<EngineToolStateComponent>());
                toolState = persistentToolState;

                if (persistentGizmoStateReady)
                {
                    auto& gizmo = world.hasAny<EngineGizmoStateComponent>()
                                      ? world.getSingleton<EngineGizmoStateComponent>()
                                      : world.createSingleton<EngineGizmoStateComponent>();
                    gizmo       = persistentGizmoState;
                }

                if (persistentDebugDrawReady)
                    gts::debugdraw::ensureSettings(world) = persistentDebugDrawSettings;
            }
            shellSystem.prepareVisibility(ctx);
            capturePersistentState(ctx.world);
            const int width =
                std::max(1, static_cast<int>(std::round(gts::rendering::controllerContext(ctx).windowPixelWidth)));
            const int height =
                std::max(1, static_cast<int>(std::round(gts::rendering::controllerContext(ctx).windowPixelHeight)));
            publishEngineToolWorkspace(
                ctx.world, width, height, persistentToolState.visible, shellSystem.currentWorkspace());
        }

        ToolExecutionInputs                execution;
        EngineToolShellSystem              shellSystem;
        EngineToolCameraSystem             cameraSystem;
        EngineGizmoSystem                  gizmoSystem;
        EngineToolDebugDrawSystem          toolDebugDrawSystem;
        EngineToolWorldPickerSystem        worldPickerSystem;
        EngineToolSelectionHighlightSystem selectionHighlightSystem;
        gts::debugdraw::DebugDrawSystem    debugDrawSystem;

        EngineToolStateComponent                   persistentToolState;
        EngineGizmoStateComponent                  persistentGizmoState;
        gts::debugdraw::DebugDrawSettingsComponent persistentDebugDrawSettings;
        std::string                                activeSceneName;
        bool                                       persistentGizmoStateReady = false;
        bool                                       persistentDebugDrawReady  = false;
        ToolStartupOptions                         startupOptions;
        bool                                       startupOptionsPending = false;

        void runSystem(ECSControllerSystem& system, const EcsControllerContext& ctx)
        {
            const auto start = std::chrono::steady_clock::now();
            system.update(ctx);
            const auto  end = std::chrono::steady_clock::now();
            const float ms  = std::chrono::duration<float, std::milli>(end - start).count();

            const auto flushStart = std::chrono::steady_clock::now();
            ctx.world.flushCommands();
            const auto  flushEnd = std::chrono::steady_clock::now();
            const float flushMs  = std::chrono::duration<float, std::milli>(flushEnd - flushStart).count();

            ctx.world.recordExternalControllerTimingSample(system.getName(), execution.timingGroup, ms, flushMs);
        }

        void resetSceneSystems()
        {
            shellSystem              = EngineToolShellSystem{execution.preview, shellSystem.currentWorkspace()};
            cameraSystem             = EngineToolCameraSystem{};
            gizmoSystem              = EngineGizmoSystem{};
            toolDebugDrawSystem      = EngineToolDebugDrawSystem{};
            worldPickerSystem        = EngineToolWorldPickerSystem{};
            selectionHighlightSystem = EngineToolSelectionHighlightSystem{};
            debugDrawSystem          = gts::debugdraw::DebugDrawSystem{};

            shellSystem.setDebugName(gts::detail::typeName<EngineToolShellSystem>());
            cameraSystem.setDebugName(gts::detail::typeName<EngineToolCameraSystem>());
            gizmoSystem.setDebugName(gts::detail::typeName<EngineGizmoSystem>());
            toolDebugDrawSystem.setDebugName(gts::detail::typeName<EngineToolDebugDrawSystem>());
            worldPickerSystem.setDebugName(gts::detail::typeName<EngineToolWorldPickerSystem>());
            selectionHighlightSystem.setDebugName(gts::detail::typeName<EngineToolSelectionHighlightSystem>());
            debugDrawSystem.setDebugName(gts::detail::typeName<gts::debugdraw::DebugDrawSystem>());
        }

        void capturePersistentState(ECSWorld& world)
        {
            if (world.hasAny<EngineToolStateComponent>())
                persistentToolState = world.getSingleton<EngineToolStateComponent>();

            if (world.hasAny<EngineGizmoStateComponent>())
            {
                persistentGizmoState      = world.getSingleton<EngineGizmoStateComponent>();
                persistentGizmoStateReady = true;
            }

            if (world.hasAny<gts::debugdraw::DebugDrawSettingsComponent>())
            {
                persistentDebugDrawSettings = world.getSingleton<gts::debugdraw::DebugDrawSettingsComponent>();
                persistentDebugDrawReady    = true;
            }
        }
    };

    EngineToolRuntime::EngineToolRuntime(ToolExecutionInputs execution)
        : impl(std::make_unique<Impl>(std::move(execution)))
    {
    }
    EngineToolRuntime::~EngineToolRuntime() = default;

    const char* EngineToolRuntime::name() const
    {
        return "tools";
    }

    void EngineToolRuntime::registerInputBindings(InputBindingRegistry& input)
    {
        gts::input::defaults::tools::install(input);
    }

    void EngineToolRuntime::prepare(const EcsControllerContext& ctx)
    {
        impl->prepare(ctx);
    }
    void EngineToolRuntime::update(const EcsControllerContext& ctx)
    {
        impl->prepare(ctx);

        impl->runSystem(impl->shellSystem, ctx);
        impl->runSystem(impl->cameraSystem, ctx);
        impl->runSystem(impl->gizmoSystem, ctx);
        impl->runSystem(impl->toolDebugDrawSystem, ctx);
        impl->runSystem(impl->worldPickerSystem, ctx);
        impl->runSystem(impl->selectionHighlightSystem, ctx);
        impl->runSystem(impl->debugDrawSystem, ctx);

        impl->capturePersistentState(ctx.world);
    }
    uint32_t EngineToolRuntime::controllerSystemCount() const
    {
        return 7;
    }
    void EngineToolRuntime::shutdown()
    {
        impl->shellSystem.shutdown();
    }

    void EngineToolRuntime::setStartupOptions(ToolStartupOptions options)
    {
        impl->startupOptions        = std::move(options);
        impl->startupOptionsPending = impl->startupOptions.hasAnyToolState();
    }
} // namespace gts::tools
