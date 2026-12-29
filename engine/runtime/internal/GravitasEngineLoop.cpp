#include "GravitasEngineImpl.h"
#include "AudioRuntime.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <variant>
#include "ClothComponent.h"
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
    int width, height;
    platform.graphics().getViewportSize(width, height);
    if (width > 0 && height > 0)
    {
        window = RenderViewportRect::full(width, height);
        renderingRuntime->ui()->setOutputSize(width, height);
    }
}

EcsControllerContext GravitasEngine::Impl::buildControllerContext(ECSWorld& world)
{
    gts::execution::ensureExecutionPolicy(world);
    GtsScene* activeScene = sceneManager.getActiveScene();

    EcsControllerContext ctx{.world = world, .frameData = {}};
    auto&                rendering                                      = gts::rendering::controllerContext(ctx);
    rendering.resources                                                 = renderingRuntime->resources();
    rendering.uiResources                                               = rendering.resources;
    gts::model::controllerContext(ctx).models                           = &modelRegistry;
    gts::model::controllerContext(ctx).installer                        = &modelInstaller;
    ctx.frameData.edit<const gts::rendering::RendererWorldInstaller*>() = &rendererInstaller;
    ctx.frameData.edit<gts::JobSystem*>()                                = &jobs;
    ctx.input                                                           = &platform.inputBindings();
    ctx.time                                                            = &timeContext;
    ctx.engineCommands                                                  = &engineCommands;
    gts::ui::controllerContext(ctx).ui                                  = renderingRuntime->ui();
    gts::physics::controllerContext(ctx).physics =
        activeScene == nullptr ? nullptr : gts::physics::findScenePhysics(*activeScene);
    ctx.registeredScenes               = &sceneManager.getRegisteredScenes();
    ctx.activeSceneName                = &sceneManager.getActiveSceneName();
    rendering.window                   = window;
    rendering.sceneViewport            = rendering.window;
    if (audioRuntime && activeScene)
        audioRuntime->supply(*activeScene, ctx);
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
        static constexpr std::string_view editingActions[]{"engine.ui_cancel",
                                                           "engine.ui_nav_next",
                                                           "engine.ui_nav_previous",
                                                           "engine.toggle_ui",
                                                           "engine.tools_toggle",
                                                           "engine.debug_overlay",
                                                           "engine.screenshot"};
        std::span<const std::string_view> keyboardActions;
        if (renderingRuntime->ui()->hasTextInputFocus())
            keyboardActions = editingActions;
        platform.beginFrame(keyboardActions);
        refreshWindowMetrics();

        // engine-level actions (pause, quit) — run before tick advance.
        auto& input = platform.inputBindings();
        const bool closeRequested = input.isPressed("engine.close");
        if (input.isPressed("engine.pause"))
            gameLoop.paused = !gameLoop.paused;
        if (input.isPressed("engine.debug_overlay"))
            platform.graphics().toggleDebugOverlay();
        if (input.isPressed("engine.debug_overlay_page"))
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
        timeContext.deltaTime       = gameLoop.simulationDt();
        timeContext.frame           = timer.getFrameCount();
        timeContext.simulationAlpha = gameLoop.alpha();

        ECSWorld& world = sceneManager.getActiveScene()->getWorld();
        EcsControllerContext ctrlCtx = buildControllerContext(world);
        world.beginControllerFrame(ctrlCtx);
        if (toolRuntime)
            toolRuntime->prepare(ctrlCtx);
        renderingRuntime->prepareViewport(ctrlCtx);
        renderingRuntime->dispatchUiInput(&input, window, timeContext.frame);
        // Escape is shared with UI cancel. Only an unconsumed close ends the loop.
        if (closeRequested && !renderingRuntime->ui()->dispatchResult().cancelConsumed)
            break;

        // Exclusive editor surfaces own the frame. Consume fixed input edges without advancing the scene.
        const bool editorFrame   = toolRuntime && toolRuntime->updateExclusiveFrame(*renderingRuntime->ui(), realDt);
        const bool simulateScene = !editorFrame && (!toolRuntime || toolRuntime->runsScene(world));
        lastSimulationTickCount  = simulateScene ? static_cast<uint32_t>(std::max(0, ticks)) : 0;
        {
            const auto simStart = std::chrono::steady_clock::now();
            for (int i = 0; i < ticks; ++i)
            {
                if (simulateScene)
                {
                    EcsSimulationContext simCtx{world, gameLoop.simulationDt(), &input};
                    sceneManager.getActiveScene()->onUpdateSimulation(simCtx);
                }
                input.finishSimulationTick();
            }
            const auto simEnd = std::chrono::steady_clock::now();
            lastSimCpuMs      = std::chrono::duration<float, std::milli>(simEnd - simStart).count();
        }

        // Controller systems — timed for CPU profiling
        lastCtrlCpuMs = 0;
        bool runScene = simulateScene;
        if (!editorFrame)
        {
            const auto           ctrlStart = std::chrono::steady_clock::now();
            if (toolRuntime)
            {
                if (toolRuntime->applyCommands(ctrlCtx))
                {
                    runScene = toolRuntime->runsScene(world);
                    renderingRuntime->prepareViewport(ctrlCtx);
                }
                // Author the tool camera before the scene resolves transforms and publishes the view.
                toolRuntime->updateBeforeScene(ctrlCtx, runScene);
            }
            if (runScene)
            {
                sceneManager.getActiveScene()->onUpdateControllers(ctrlCtx);
                gts::physics::advanceCloth(world, gameLoop.paused ? 0.0 : realDt, &jobs);
                if (toolRuntime)
                    toolRuntime->updateAfterScene(ctrlCtx);
            }
            const auto ctrlEnd = std::chrono::steady_clock::now();
            lastCtrlCpuMs      = std::chrono::duration<float, std::milli>(ctrlEnd - ctrlStart).count();
        }

        if (audioRuntime)
            audioRuntime->advance(realDt, gameLoop.paused || !runScene);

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
            renderingRuntime->renderFrame(realDt,
                                          *activeScene,
                                          timeContext,
                                          lastSimulationTickCount,
                                          lastSimCpuMs,
                                          lastCtrlCpuMs,
                                          lastFrameCpuMs,
                                          toolRuntime == nullptr ? 0u : toolRuntime->controllerSystemCount(),
                                          window,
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
