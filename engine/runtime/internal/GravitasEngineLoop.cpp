#include "GravitasEngineImpl.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <variant>
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EcsSimulationContext.h"
#include "EngineToolRuntime.h"
#include "GtsCommand.h"
#include "GtsCommandConsumer.h"
#include "GtsModelControllerContext.h"
#include "GtsScene.h"
#include "IGtsGraphicsModule.h"
#include "IResourceProvider.h"
#include "PhysicsControllerContext.h"
#include "RenderingControllerContext.h"
#include "RenderingRuntime.h"
#include "RenderViewport.h"
#include "SceneExecutionPolicy.h"
#include "ScenePhysics.h"
#include "Timer.h"
#include "UiControllerContext.h"
#include "UiSystem.h"

void GravitasEngine::Impl::refreshWindowMetrics()
{
    platform.graphics().getViewportSize(windowPixelWidth, windowPixelHeight);
    windowAspectRatio = RenderViewportRect::full(windowPixelWidth, windowPixelHeight).aspect();
}

EcsControllerContext GravitasEngine::Impl::buildControllerContext(ECSWorld& world)
{
    gts::execution::ensureExecutionPolicy(world);
    GtsScene* activeScene = sceneManager.getActiveScene();

    EcsControllerContext ctx{.world = world, .frameData = {}};
    auto&                rendering                       = gts::rendering::controllerContext(ctx);
    rendering.resources                                  = renderingRuntime->resources();
    rendering.uiResources                                = rendering.resources;
    gts::model::controllerContext(ctx).models            = &modelRegistry;
    gts::model::controllerContext(ctx).modelRealizations = &modelRealizations;
    ctx.input                                            = &platform.inputBindings();
    ctx.time                                             = &timeContext;
    ctx.engineCommands                                   = &engineCommands;
    gts::ui::controllerContext(ctx).ui                   = renderingRuntime->ui();
    gts::physics::controllerContext(ctx).physics =
        activeScene == nullptr ? nullptr : gts::physics::findScenePhysics(*activeScene);
    ctx.registeredScenes               = &sceneManager.getRegisteredScenes();
    ctx.activeSceneName                = &sceneManager.getActiveSceneName();
    rendering.windowAspectRatio        = windowAspectRatio;
    rendering.windowPixelWidth         = static_cast<float>(windowPixelWidth);
    rendering.windowPixelHeight        = static_cast<float>(windowPixelHeight);
    rendering.sceneViewportPixelX      = 0.0f;
    rendering.sceneViewportPixelY      = 0.0f;
    rendering.sceneViewportPixelWidth  = static_cast<float>(windowPixelWidth);
    rendering.sceneViewportPixelHeight = static_cast<float>(windowPixelHeight);
    rendering.sceneViewportAspectRatio = windowAspectRatio;
    return ctx;
}

void GravitasEngine::Impl::start()
{
    if (shutdownComplete || sceneManager.getActiveScene() == nullptr)
        throw std::logic_error("Engine start requires a loaded scene and a live runtime");
    // a global engine timer
    Timer timer;
    engineRunning = true;

    // order in the function calls matters a lot, especially for the input system!!!
    while (engineRunning && platform.graphics().isWindowOpen())
    {
        const auto loopStart = std::chrono::steady_clock::now();

        // tick the engine timer
        const float realDt            = timer.tick();
        timeContext.unscaledDeltaTime = realDt;

        // snapshot previous frame, poll OS events, then derive action states
        platform.beginFrame();
        refreshWindowMetrics();

        // engine-level actions (pause, quit) — run before tick advance.
        auto& input = platform.inputBindings();
        const bool closeRequested = input.isPressed("engine.close");
        const bool editing        = renderingRuntime->ui()->hasTextInputFocus();
        if (!editing && input.isPressed("engine.pause"))
            gameLoop.paused = !gameLoop.paused;
        if (input.isPressed("engine.debug_overlay"))
            platform.graphics().toggleDebugOverlay();
        if (!editing && input.isPressed("engine.debug_overlay_page"))
            platform.graphics().cycleDebugOverlayPage();
        if (input.isPressed("engine.screenshot"))
            platform.graphics().requestScreenshot();
        if (input.isPressed("engine.toggle_ui"))
        {
            uiEnabled = !uiEnabled;
            renderingRuntime->setUiEnabled(uiEnabled);
            std::cout << (uiEnabled ? "UI: ON" : "UI: OFF") << std::endl;
        }

        input.setPaused(gameLoop.paused);

        // Fixed timestep simulation ticks — timed for CPU profiling
        const int ticks             = gameLoop.advance(realDt);
        lastSimulationTickCount     = static_cast<uint32_t>(std::max(0, ticks));
        timeContext.deltaTime       = gameLoop.simulationDt();
        timeContext.frame           = timer.getFrameCount();
        timeContext.simulationAlpha = gameLoop.alpha();

        ECSWorld& world = sceneManager.getActiveScene()->getWorld();
        renderingRuntime->dispatchUiInput(&input, windowPixelWidth, windowPixelHeight, timeContext.frame);
        // Escape is shared with UI cancel. Only an unconsumed close ends the loop.
        if (closeRequested && !renderingRuntime->ui()->dispatchResult().cancelConsumed)
            break;

        {
            const auto simStart = std::chrono::steady_clock::now();
            for (int i = 0; i < ticks; ++i)
            {
                EcsSimulationContext simCtx{world, gameLoop.simulationDt(), &input};
                sceneManager.getActiveScene()->onUpdateSimulation(simCtx);
                input.finishSimulationTick();
            }
            const auto simEnd = std::chrono::steady_clock::now();
            lastSimCpuMs      = std::chrono::duration<float, std::milli>(simEnd - simStart).count();
        }

        // Controller systems — timed for CPU profiling
        {
            const auto           ctrlStart = std::chrono::steady_clock::now();
            EcsControllerContext ctrlCtx   = buildControllerContext(world);
            if (toolRuntime != nullptr)
                toolRuntime->prepare(ctrlCtx);
            EcsControllerContext sceneCtx = buildControllerContext(world);
            renderingRuntime->applySceneViewportMetrics(sceneCtx, windowPixelWidth, windowPixelHeight);
            sceneManager.getActiveScene()->onUpdateControllers(sceneCtx);
            if (toolRuntime != nullptr)
                toolRuntime->update(ctrlCtx);
            const auto ctrlEnd = std::chrono::steady_clock::now();
            lastCtrlCpuMs      = std::chrono::duration<float, std::milli>(ctrlEnd - ctrlStart).count();
        }

        world.flushEvents();
        GtsCommandConsumer::consumeMatchingExtensions(engineCommands,
                                                      [this](const GtsExtensionCommand& command)
                                                      {
                                                          return renderingRuntime->applyExtensionCommand(command);
                                                      });
        if (toolScreenshotAutomationEnabled)
        {
            toolScreenshotElapsed += std::max(0.0f, realDt);
            if (toolScreenshotsRequested < toolScreenshotPreset.count &&
                toolScreenshotElapsed + 0.0001f >= toolScreenshotNextAt)
            {
                platform.graphics().requestScreenshot(toolScreenshotPreset.directory);
                ++toolScreenshotsRequested;
                if (toolScreenshotsRequested >= toolScreenshotPreset.count)
                {
                    toolScreenshotAutomationEnabled = false;
                    toolScreenshotExitAfterRender   = toolScreenshotPreset.exitAfterCapture;
                }
                else
                    toolScreenshotNextAt = toolScreenshotElapsed + toolScreenshotInterval;
            }
        }
        // render call
        {

            GtsScene* activeScene = sceneManager.getActiveScene();
            refreshWindowMetrics();
            renderingRuntime->renderFrame(realDt,
                                          *activeScene,
                                          timeContext,
                                          lastSimulationTickCount,
                                          lastSimCpuMs,
                                          lastCtrlCpuMs,
                                          lastFrameCpuMs,
                                          toolRuntime == nullptr ? 0u : toolRuntime->controllerSystemCount(),
                                          windowPixelWidth,
                                          windowPixelHeight,
                                          profiler);
        }
        for (auto& cmd : GtsCommandConsumer::takePendingCommands(engineCommands))
        {
            if (std::holds_alternative<GtsTogglePauseCommand>(cmd))
            {
                gameLoop.paused = !gameLoop.paused;
                std::cout << (gameLoop.paused ? "Paused" : "Resumed") << std::endl;
            }
            else if (auto* changeScene = std::get_if<GtsChangeSceneCommand>(&cmd))
            {
                switchScene(changeScene->name, changeScene->transitionData.get());
            }
            else if (std::holds_alternative<GtsQuitCommand>(cmd))
            {
                engineRunning = false;
            }
        }
        if (toolScreenshotExitAfterRender)
            engineRunning = false;
        toolScreenshotExitAfterRender = false;

        const auto preSleepLoopEnd = std::chrono::steady_clock::now();
        if (maxFrameRate > 0)
        {
            const auto targetFrameDuration = std::chrono::duration<float>(1.0f / static_cast<float>(maxFrameRate));
            const auto elapsed             = preSleepLoopEnd - loopStart;
            if (elapsed < targetFrameDuration)
            {
                std::this_thread::sleep_for(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(targetFrameDuration - elapsed));
            }
        }

        // Store total loop time for next frame's frameCpuMs stat
        const auto loopEnd = std::chrono::steady_clock::now();
        lastFrameCpuMs     = std::chrono::duration<float, std::milli>(loopEnd - loopStart).count();
    }

    shutdown();
}
