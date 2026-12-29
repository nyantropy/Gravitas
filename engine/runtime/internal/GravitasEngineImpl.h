#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "GravitasEngine.h"
#include "GtsPlatform.h"
#include "JobSystem.h"
#include "GtsGameLoop.h"
#include "TimeContext.h"
#include "GtsCommandBuffer.h"
#include "EngineServiceRegistry.h"
#include "GtsModelRegistry.h"
#include "GtsModelControllerContext.h"
#include "GtsModelRealizationCache.h"
#include "SceneManager.h"
#include "ProfileAccumulator.h"
#include "RenderViewport.h"
#include "RendererWorldInstaller.h"
#include "ToolLaunchPreset.h"
struct EcsControllerContext;
class ECSWorld;
class IEngineModule;
namespace gts::audio
{
    class AudioRuntime;
}
namespace gts::rendering
{
    class RenderingRuntime;
}
namespace gts::tools
{
    class EngineToolRuntime;
}

struct GravitasEngine::Impl
{
    friend class GravitasEngine;

    private:
    // how the engine is configured
    const EngineConfig engineConfig;

    // Graphics and the runtime modules borrow these workers through shutdown.
    gts::JobSystem jobs;

    // OS-facing subsystems: graphics, windowing, input
    GtsPlatform platform;

    // Fixed-timestep accumulator
    GtsGameLoop gameLoop;

    // installed engine-level service registry and module lifecycle hooks
    EngineServiceRegistry                        serviceRegistry;
    GtsModelRegistry                             modelRegistry;
    GtsModelRealizationCache                     modelRealizations;
    const gts::rendering::RendererWorldInstaller rendererInstaller;
    const gts::model::ModelWorldInstaller        modelInstaller;
    // Entries borrow the runtime modules until reverse unregistration during shutdown.
    std::vector<IEngineModule*> engineModules;

    // renderer runtime integration
    std::unique_ptr<gts::rendering::RenderingRuntime> renderingRuntime;

    std::unique_ptr<gts::audio::AudioRuntime> audioRuntime;

    // the scene manager
    SceneManager sceneManager;

    // global development tooling runtime
    std::unique_ptr<gts::tools::EngineToolRuntime> toolRuntime;

    // Per-frame state — persistent fields for building EcsControllerContext
    TimeContext        timeContext;
    GtsCommandBuffer   engineCommands;
    RenderViewportRect window;
    bool               uiEnabled    = true;
    int                maxFrameRate = 0;

    bool engineRunning = true;

    gts::tools::ToolScreenshotPreset toolScreenshotPreset;
    bool                             toolScreenshotAutomationEnabled = false;
    bool                             toolScreenshotExitAfterRender   = false;
    float                            toolScreenshotElapsed           = 0.0f;
    float                            toolScreenshotNextAt            = 0.0f;
    float                            toolScreenshotInterval          = 1.0f;
    uint32_t                         toolScreenshotsRequested        = 0;

    // Per-frame CPU timing buckets accumulated in start(), consumed in render()
    // Rendering now runs directly within start().
    float              lastSimCpuMs            = 0.0f;
    float              lastCtrlCpuMs           = 0.0f;
    float              lastFrameCpuMs          = 0.0f;
    uint32_t           lastSimulationTickCount = 0;
    ProfileAccumulator profiler;

    void installEngineModule(IEngineModule& module);

    void refreshWindowMetrics();

    // Build an EcsControllerContext from the engine's current frame state.
    // physics is sourced from the active scene so it is always up to date.
    EcsControllerContext buildControllerContext(ECSWorld& world);

    void unloadActiveScene();

    bool switchScene(std::string name, const GtsSceneTransitionData* data);

    public:
    explicit Impl(EngineConfig config);

    ~Impl();

    void applyToolLaunchPreset(const gts::tools::ToolLaunchPreset& preset);

    void start();

    private:
    bool shutdownComplete = false;

    void shutdown();
};
