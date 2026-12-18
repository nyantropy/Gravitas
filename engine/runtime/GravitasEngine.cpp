#include "GravitasEngine.h"
#include "GtsCommandConsumer.h"
#include "SceneExecutionPolicy.h"

#include "PhysicsControllerContext.h"
#include "ScenePhysics.h"
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include "GtsModelControllerContext.h"
#include <algorithm>
#include <memory>
#include <iostream>
#include <chrono>
#include <thread>
#include <variant>
#include <vector>
#include <stdexcept>

#include "EngineConfig.h"
#include "Timer.h"
#include "TimeContext.h"

#include "GtsPlatform.h"
#include "input/EngineControlBindings.hpp"
#include "GtsGameLoop.h"

#include "SceneManager.h"
#include "GtsScene.h"

#include "GtsCommand.h"
#include "GtsCommandBuffer.h"
#include "EngineServiceRegistry.h"
#include "GtsModelRegistry.h"
#include "GtsModelRealizationCache.h"
#include "IEngineModule.h"
#include "rendering/GraphicsBackendInstaller.h"
#include "GraphicsBackendRegistry.h"
#include "ProfileAccumulator.h"
#include "RenderingRuntime.h"
#include "EngineToolRuntime.hpp"
#include "ToolLaunchPreset.h"

#include "EcsSimulationContext.h"
#include "EcsControllerContext.h"

struct GravitasEngine::Impl
{
    private:
    // how the engine is configured
    const EngineConfig engineConfig;

    // OS-facing subsystems: graphics, windowing, input
    GtsPlatform platform;

    // Fixed-timestep accumulator
    GtsGameLoop gameLoop;

    // a global engine timer
    std::unique_ptr<Timer> timer;

    // installed engine-level service registry and module lifecycle hooks
    EngineServiceRegistry       serviceRegistry;
    GtsModelRegistry            modelRegistry;
    GtsModelRealizationCache    modelRealizations;
    std::vector<IEngineModule*> engineModules;

    // renderer runtime integration
    std::unique_ptr<gts::rendering::RenderingRuntime> renderingRuntime;

    // the scene manager
    std::unique_ptr<SceneManager> sceneManager;

    // global development tooling runtime
    std::unique_ptr<gts::tools::EngineToolRuntime> toolRuntime;

    // Per-frame state — persistent fields for building EcsControllerContext
    TimeContext      timeContext;
    GtsCommandBuffer engineCommands;
    float            windowAspectRatio = 1.0f;
    int              windowPixelWidth  = 1;
    int              windowPixelHeight = 1;
    bool             uiEnabled         = true;
    int              maxFrameRate      = 0;

    bool engineRunning = true;

    gts::tools::ToolScreenshotPreset toolScreenshotPreset;
    bool                             toolScreenshotAutomationEnabled = false;
    bool                             toolScreenshotExitAfterRender   = false;
    float                            toolScreenshotElapsed           = 0.0f;
    float                            toolScreenshotNextAt            = 0.0f;
    float                            toolScreenshotInterval          = 1.0f;
    uint32_t                         toolScreenshotsRequested        = 0;

    // Per-frame CPU timing buckets accumulated in start(), consumed in render()
    float              lastSimCpuMs            = 0.0f;
    float              lastCtrlCpuMs           = 0.0f;
    float              lastFrameCpuMs          = 0.0f;
    uint32_t           lastSimulationTickCount = 0;
    ProfileAccumulator profiler;

    // registered graphics backends installed before platform creation
    static gts::rendering::GraphicsBackendRegistry createDefaultGraphicsBackendRegistry()
    {
        gts::rendering::GraphicsBackendRegistry registry;
        gts::rendering::installDefaultGraphicsBackends(registry);
        return registry;
    }

    void installEngineModule(IEngineModule& module)
    {
        engineModules.push_back(&module);
        module.registerServices(serviceRegistry);
        module.registerInputBindings(*platform.getInputBindingRegistry());
    }

    void uninstallEngineModules()
    {
        for (auto it = engineModules.rbegin(); it != engineModules.rend(); ++it)
            (*it)->unregisterServices(serviceRegistry);
        engineModules.clear();
        serviceRegistry.clear();
    }

    void refreshWindowMetrics()
    {
        platform.getViewportSize(windowPixelWidth, windowPixelHeight);
        windowAspectRatio = platform.getAspectRatio();
    }

    // Build an EcsControllerContext from the engine's current frame state.
    // physics is sourced from the active scene so it is always up to date.
    EcsControllerContext buildControllerContext(ECSWorld& world)
    {
        gts::execution::ensureExecutionPolicy(world);
        GtsScene* activeScene = sceneManager->getActiveScene();

        EcsControllerContext ctx{world};
        auto&                rendering                       = gts::rendering::controllerContext(ctx);
        rendering.resources                                  = renderingRuntime->resources();
        rendering.uiResources                                = rendering.resources;
        gts::model::controllerContext(ctx).models            = &modelRegistry;
        gts::model::controllerContext(ctx).modelRealizations = &modelRealizations;
        ctx.input                                            = platform.getInputBindingRegistry();
        ctx.time                                             = &timeContext;
        ctx.engineCommands                                   = &engineCommands;
        gts::ui::controllerContext(ctx).ui                   = renderingRuntime->ui();
        gts::physics::controllerContext(ctx).physics =
            activeScene == nullptr ? nullptr : gts::physics::findScenePhysics(*activeScene);
        ctx.registeredScenes               = &sceneManager->getRegisteredScenes();
        ctx.activeSceneName                = &sceneManager->getActiveSceneName();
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

    void unloadActiveScene()
    {
        GtsScene* activeScene = sceneManager->getActiveScene();
        if (activeScene == nullptr)
            return;

        ECSWorld&            world     = activeScene->getWorld();
        EcsControllerContext unloadCtx = buildControllerContext(world);
        for (auto it = engineModules.rbegin(); it != engineModules.rend(); ++it)
            (*it)->beforeSceneUnload(*activeScene, unloadCtx);

        // Retained compositions borrow scene-owned fonts, runtime and grid data.
        // Destroy their mounts/callbacks while those owners are still alive.
        renderingRuntime->clearUi();
        activeScene->unload(unloadCtx);
        sceneManager->clearActiveScene();

        for (auto it = engineModules.rbegin(); it != engineModules.rend(); ++it)
            (*it)->afterSceneUnload(serviceRegistry);
    }

    void loadScene(std::string name, const GtsSceneTransitionData* data)
    {
        renderingRuntime->clearUi();
        platform.getInputBindingRegistry()->clearContextStack();
        sceneManager->setActiveScene(std::move(name));
        renderingRuntime->setUiEnabled(uiEnabled);

        GtsScene*            activeScene = sceneManager->getActiveScene();
        ECSWorld&            world       = activeScene->getWorld();
        EcsControllerContext loadCtx     = buildControllerContext(world);
        for (IEngineModule* module : engineModules)
            module->beforeSceneLoad(*activeScene, loadCtx);

        if (toolRuntime != nullptr)
            toolRuntime->prepare(loadCtx);
        renderingRuntime->applySceneViewportMetrics(loadCtx, windowPixelWidth, windowPixelHeight);
        activeScene->onLoad(loadCtx, data);

        for (IEngineModule* module : engineModules)
            module->afterSceneLoad(*activeScene, loadCtx);
    }

    bool switchScene(std::string name, const GtsSceneTransitionData* data)
    {
        if (!sceneManager->hasScene(name))
        {
            std::cerr << "Scene request rejected; scene is not registered: " << name << '\n';
            return false;
        }
        platform.waitForGraphicsIdle();
        unloadActiveScene();
        loadScene(std::move(name), data);
        return true;
    }

    // render call
    void render(float dt)
    {
        GtsScene* activeScene = sceneManager->getActiveScene();
        refreshWindowMetrics();
        renderingRuntime->renderFrame(dt,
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

    // command callback from lower level architectures
    GraphicsSettingsApplyResult applyGraphicsSettingsCommand(const GraphicsSettings& settings)
    {
        const auto result = platform.applyGraphicsSettings(settings);
        if (result.accepted())
        {
            maxFrameRate = settings.framePacing.maxFrameRate;
            renderingRuntime->setVisibilityEnabled(settings.rendering.frustumCullingEnabled);
        }
        else
            std::cerr << "Graphics settings rejected: " << result.message << '\n';
        return result;
    }

    void applyPendingRenderCommands()
    {
        GtsCommandConsumer::consumeMatchingExtensions(engineCommands,
                                                     [this](const GtsExtensionCommand& command)
                                                     {
                                                         return renderingRuntime->applyExtensionCommand(command);
                                                     });
    }

    void applyCommands()
    {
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
    }

    public:
    explicit Impl(EngineConfig config)
        : engineConfig(std::move(config)), platform(engineConfig.graphics, createDefaultGraphicsBackendRegistry())
    {
        if (engineConfig.tools.debugOverlayEnabledByDefault)
            platform.toggleDebugOverlay();
        gts::input::defaults::engine::install(*platform.getInputBindingRegistry());
        gameLoop.init(engineConfig);
        maxFrameRate     = engineConfig.graphics.settings.framePacing.maxFrameRate;
        sceneManager     = std::make_unique<SceneManager>();
        renderingRuntime = std::make_unique<gts::rendering::RenderingRuntime>(
            engineConfig.graphics.settings.rendering.frustumCullingEnabled,
            *platform.getGraphics(),
            gts::execution::selectFrameBuildMode,
            [this](const GraphicsSettings& settings)
            {
                return applyGraphicsSettingsCommand(settings);
            });
        serviceRegistry.registerService(modelRegistry);
        serviceRegistry.registerService(modelRealizations);
        installEngineModule(*renderingRuntime);
        if (engineConfig.tools.enabled)
        {
            toolRuntime = std::make_unique<gts::tools::EngineToolRuntime>(gts::tools::ToolExecutionInputs{
                gts::execution::groups::Tools, gts::execution::rendererExecutionInputs()});
            installEngineModule(*toolRuntime);
        }
    }

    ~Impl()
    {
        shutdown();
    }

    void registerScene(std::string name, SceneManager::SceneFactory factory, RegisteredSceneInfo info = {})
    {
        sceneManager->registerScene(std::move(name), std::move(factory), std::move(info));
    }

    bool setActiveScene(std::string name, std::unique_ptr<GtsSceneTransitionData> data)
    {
        return switchScene(std::move(name), data.get());
    }

    void applyToolLaunchPreset(const gts::tools::ToolLaunchPreset& preset)
    {
        if (toolRuntime != nullptr)
            toolRuntime->setStartupOptions(preset.tools);

        toolScreenshotPreset            = preset.screenshots;
        toolScreenshotAutomationEnabled = toolScreenshotPreset.enabled && toolScreenshotPreset.count > 0;
        toolScreenshotExitAfterRender   = false;
        toolScreenshotElapsed           = 0.0f;
        toolScreenshotsRequested        = 0;
        toolScreenshotNextAt            = std::max(0.0f, toolScreenshotPreset.afterSeconds);
        toolScreenshotInterval          = std::max(toolScreenshotPreset.intervalSeconds,
                                                   engineConfig.graphics.screenshots.minSecondsBetweenScreenshots);
    }

    private:
    void processToolScreenshotAutomation(float dt)
    {
        if (!toolScreenshotAutomationEnabled)
            return;

        toolScreenshotElapsed += std::max(0.0f, dt);
        if (toolScreenshotsRequested >= toolScreenshotPreset.count)
            return;
        if (toolScreenshotElapsed + 0.0001f < toolScreenshotNextAt)
            return;

        platform.getGraphics()->requestScreenshot(toolScreenshotPreset.directory);
        ++toolScreenshotsRequested;

        if (toolScreenshotsRequested >= toolScreenshotPreset.count)
        {
            toolScreenshotAutomationEnabled = false;
            if (toolScreenshotPreset.exitAfterCapture)
                toolScreenshotExitAfterRender = true;
            return;
        }

        toolScreenshotNextAt = toolScreenshotElapsed + toolScreenshotInterval;
    }

    bool consumeToolScreenshotExitAfterRender()
    {
        const bool shouldExit         = toolScreenshotExitAfterRender;
        toolScreenshotExitAfterRender = false;
        return shouldExit;
    }

    public:
    void start()
    {
        if (shutdownComplete || sceneManager->getActiveScene() == nullptr)
            throw std::logic_error("Engine start requires a loaded scene and a live runtime");
        timer         = std::make_unique<Timer>();
        engineRunning = true;

        // order in the function calls matters a lot, especially for the input system!!!
        while (engineRunning && platform.isWindowOpen())
        {
            const auto loopStart = std::chrono::steady_clock::now();

            // tick the engine timer
            float realDt                  = timer->tick();
            timeContext.unscaledDeltaTime = realDt;

            // snapshot previous frame, poll OS events, then derive action states
            platform.beginFrame();
            refreshWindowMetrics();

            // engine-level actions (pause, quit) — run before tick advance.
            auto* input = platform.getInputBindingRegistry();
            if (input->isPressed("engine.close"))
                break;
            if (input->isPressed("engine.pause"))
                gameLoop.paused = !gameLoop.paused;
            if (input->isPressed("engine.debug_overlay"))
                platform.toggleDebugOverlay();
            if (input->isPressed("engine.debug_overlay_page"))
                platform.cycleDebugOverlayPage();
            if (input->isPressed("engine.screenshot"))
                platform.getGraphics()->requestScreenshot();
            if (input->isPressed("engine.toggle_ui"))
            {
                uiEnabled = !uiEnabled;
                renderingRuntime->setUiEnabled(uiEnabled);
                std::cout << (uiEnabled ? "UI: ON" : "UI: OFF") << std::endl;
            }

            input->setPaused(gameLoop.paused);

            // Fixed timestep simulation ticks — timed for CPU profiling
            int ticks                   = gameLoop.advance(realDt);
            lastSimulationTickCount     = static_cast<uint32_t>(std::max(0, ticks));
            timeContext.deltaTime       = gameLoop.simulationDt();
            timeContext.frame           = timer->getFrameCount();
            timeContext.simulationAlpha = gameLoop.alpha();

            ECSWorld& world = sceneManager->getActiveScene()->getWorld();
            renderingRuntime->dispatchUiInput(input, windowPixelWidth, windowPixelHeight, timeContext.frame);

            {
                const auto simStart = std::chrono::steady_clock::now();
                for (int i = 0; i < ticks; ++i)
                {
                    EcsSimulationContext simCtx{world, gameLoop.simulationDt(), input};
                    sceneManager->getActiveScene()->onUpdateSimulation(simCtx);
                    input->finishSimulationTick();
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
                sceneManager->getActiveScene()->onUpdateControllers(sceneCtx);
                if (toolRuntime != nullptr)
                    toolRuntime->update(ctrlCtx);
                const auto ctrlEnd = std::chrono::steady_clock::now();
                lastCtrlCpuMs      = std::chrono::duration<float, std::milli>(ctrlEnd - ctrlStart).count();
            }

            world.flushEvents();
            applyPendingRenderCommands();
            processToolScreenshotAutomation(realDt);
            render(realDt);
            applyCommands();
            if (consumeToolScreenshotExitAfterRender())
                engineRunning = false;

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

    private:
    bool shutdownComplete = false;

    void shutdown()
    {
        if (shutdownComplete)
            return;
        platform.waitForGraphicsIdle();
        unloadActiveScene();
        if (toolRuntime != nullptr)
        {
            toolRuntime->shutdown();
        }
        renderingRuntime->clearUi();
        uninstallEngineModules();
        toolRuntime.reset();

        // shutdown graphics module after we close the window
        platform.shutdown();
        shutdownComplete = true;
    }
};

GravitasEngine::GravitasEngine(EngineConfig config) : impl(std::make_unique<Impl>(std::move(config))) {}

GravitasEngine::~GravitasEngine() = default;

void GravitasEngine::registerScene(std::string name, SceneFactory factory, RegisteredSceneInfo info)
{
    impl->registerScene(std::move(name), std::move(factory), std::move(info));
}

bool GravitasEngine::setActiveScene(std::string name, std::unique_ptr<GtsSceneTransitionData> data)
{
    return impl->setActiveScene(std::move(name), std::move(data));
}

void GravitasEngine::applyToolLaunchPreset(const gts::tools::ToolLaunchPreset& preset)
{
    impl->applyToolLaunchPreset(preset);
}

void GravitasEngine::start()
{
    impl->start();
}
