#include "GravitasEngineImpl.h"
#include "AudioRuntime.h"
#include <algorithm>
#include <exception>
#include <iostream>
#include <memory>
#include <utility>
#include "EcsControllerContext.h"
#include "EngineControlBindings.h"
#include "EngineToolRuntime.h"
#include "GtsScene.h"
#include "IEngineModule.h"
#include "IGtsGraphicsModule.h"
#include "RenderingRuntime.h"
#include "SceneExecutionPolicy.h"

void GravitasEngine::Impl::installEngineModule(IEngineModule& module)
{
    engineModules.push_back(&module);
    module.registerServices(serviceRegistry);
    module.registerInputBindings(platform.inputBindings());
}

void GravitasEngine::Impl::unloadActiveScene()
{
    GtsScene* activeScene = sceneManager.getActiveScene();
    if (activeScene == nullptr)
    {
        renderingRuntime->clearUi();
        return;
    }

    ECSWorld&            world     = activeScene->getWorld();
    EcsControllerContext unloadCtx = buildControllerContext(world);
    for (auto it = engineModules.rbegin(); it != engineModules.rend(); ++it)
        (*it)->beforeSceneUnload(*activeScene, unloadCtx);

    // Retained compositions borrow scene-owned fonts, runtime and grid data.
    // Destroy their mounts/callbacks while those owners are still alive.
    renderingRuntime->clearUi();
    activeScene->unload(unloadCtx);
    sceneManager.clearActiveScene();

    for (auto it = engineModules.rbegin(); it != engineModules.rend(); ++it)
        (*it)->afterSceneUnload(serviceRegistry);
}

bool GravitasEngine::Impl::switchScene(std::string name, const GtsSceneTransitionData* data)
{
    if (!sceneManager.hasScene(name))
    {
        std::cerr << "Scene request rejected; scene is not registered: " << name << '\n';
        return false;
    }
    platform.graphics().waitIdle();
    unloadActiveScene();
    platform.inputBindings().clearContextStack();
    sceneManager.setActiveScene(std::move(name));
    renderingRuntime->setUiEnabled(uiEnabled);

    refreshWindowMetrics();
    GtsScene*            activeScene = sceneManager.getActiveScene();
    ECSWorld&            world       = activeScene->getWorld();
    EcsControllerContext loadCtx     = buildControllerContext(world);
    for (IEngineModule* module : engineModules)
        module->beforeSceneLoad(*activeScene, loadCtx);

    if (toolRuntime != nullptr)
        toolRuntime->prepare(loadCtx);
    renderingRuntime->prepareViewport(loadCtx);
    activeScene->onLoad(loadCtx, data);

    for (IEngineModule* module : engineModules)
        module->afterSceneLoad(*activeScene, loadCtx);
    return true;
}

GravitasEngine::Impl::Impl(EngineConfig config)
    : engineConfig(std::move(config)), jobs(GtsPlatform::jobWorkerCount()), platform(engineConfig.graphics, jobs),
      gameLoop(engineConfig.simulation), rendererInstaller{platform.graphics().getResourceProvider()},
      modelInstaller{modelRealizations, rendererInstaller.resources}
{
    if (engineConfig.tools.debugOverlayEnabledByDefault)
        platform.graphics().toggleDebugOverlay();
    gts::input::defaults::engine::install(platform.inputBindings());
    maxFrameRate     = engineConfig.graphics.settings.framePacing.maxFrameRate;
    renderingRuntime = std::make_unique<gts::rendering::RenderingRuntime>(
        engineConfig.graphics.settings.rendering.frustumCullingEnabled,
        platform.graphics(),
        gts::execution::selectFrameBuildMode,
        [this](const GraphicsSettings& settings)
        {
            // command callback from lower level architectures
            const auto result = platform.graphics().applyGraphicsSettings(settings);
            if (result.accepted())
            {
                maxFrameRate = settings.framePacing.maxFrameRate;
                renderingRuntime->setVisibilityEnabled(settings.rendering.frustumCullingEnabled);
            }
            else
                std::cerr << "Graphics settings rejected: " << result.message << '\n';
            return result;
        });
    installEngineModule(*renderingRuntime);
    if (engineConfig.audio.output != gts::audio::Output::Disabled)
    {
        audioRuntime = std::make_unique<gts::audio::AudioRuntime>(engineConfig.audio);
        installEngineModule(*audioRuntime);
    }
    if (engineConfig.tools.enabled)
    {
        toolRuntime = std::make_unique<gts::tools::EngineToolRuntime>(
            gts::tools::ToolExecutionInputs{gts::execution::groups::Tools,
                                            {gts::execution::rendererExecutionInputs(), rendererInstaller},
                                            engineConfig.tools.dialogueDirectory,
                                            engineConfig.tools.dialogueCatalog,
                                            engineConfig.tools.markerCatalog,
                                            engineConfig.tools.layoutPath});
        installEngineModule(*toolRuntime);
    }
}

GravitasEngine::Impl::~Impl()
{
    shutdown();
}

void GravitasEngine::Impl::applyToolLaunchPreset(const gts::tools::ToolLaunchPreset& preset)
{
    if (toolRuntime != nullptr)
        toolRuntime->setStartupOptions(preset.tools);

    toolScreenshotPreset            = preset.screenshots;
    toolScreenshotAutomationEnabled = toolScreenshotPreset.enabled && toolScreenshotPreset.count > 0;
    toolScreenshotExitAfterRender   = false;
    toolScreenshotElapsed           = 0.0f;
    toolScreenshotsRequested        = 0;
    toolScreenshotNextAt            = std::max(0.0f, toolScreenshotPreset.afterSeconds);
    toolScreenshotInterval =
        std::max(toolScreenshotPreset.intervalSeconds, engineConfig.graphics.screenshots.minSecondsBetweenScreenshots);
}

void GravitasEngine::Impl::shutdown()
{
    if (shutdownComplete)
        return;
    try
    {
        platform.graphics().waitIdle();
    }
    catch (const std::exception& error)
    {
        std::cerr << "Graphics shutdown wait failed: " << error.what() << '\n';
    }
    unloadActiveScene();
    if (toolRuntime != nullptr)
    {
        toolRuntime->shutdown();
    }
    for (auto it = engineModules.rbegin(); it != engineModules.rend(); ++it)
        (*it)->unregisterServices(serviceRegistry);
    engineModules.clear();
    serviceRegistry.clear();
    toolRuntime.reset();
    audioRuntime.reset();

    // shutdown graphics module after we close the window
    platform.graphics().shutdown();
    shutdownComplete = true;
}
