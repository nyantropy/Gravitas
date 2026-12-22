#include "RenderingRuntime.h"
#include "CameraDefaultBindings.h"
#include "input/UiDefaultBindings.h"
#include "EngineServiceRegistry.h"
#include "FrustumCullingStrategy.h"
#include "IGtsGraphicsModule.h"
#include "IResourceProvider.h"
#include "InputBindingRegistry.h"
#include "RenderPipeline.h"
#include "UiSystem.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace gts::rendering
{
    RenderingRuntime::RenderingRuntime(bool                     frustumCullingEnabled,
                                       IGtsGraphicsModule&      graphics,
                                       FrameBuildModeSelector   frameBuildModeSelector,
                                       GraphicsSettingsCallback graphicsSettingsCallback)
        : graphics(graphics), frameBuildModeSelector(frameBuildModeSelector),
          graphicsSettingsCallback(std::move(graphicsSettingsCallback)),
          renderPipeline(
              std::make_unique<RenderPipeline>(std::make_unique<FrustumCullingStrategy>(frustumCullingEnabled))),
          uiSystem(std::make_unique<UiSystem>(graphics.getResourceProvider(), graphics.textClipboard()))
    {
        if (frameBuildModeSelector == nullptr)
            throw std::invalid_argument("RenderingRuntime requires a frame-build selector");
    }

    RenderingRuntime::~RenderingRuntime() = default;

    const char* RenderingRuntime::name() const
    {
        return "rendering";
    }

    void RenderingRuntime::registerInputBindings(InputBindingRegistry& input)
    {
        gts::input::defaults::ui::install(input);
        gts::input::defaults::camera::install(input);
    }

    void RenderingRuntime::registerServices(EngineServiceRegistry& services)
    {
        services.registerService(*this);
        services.registerService(*uiSystem);
        if (IResourceProvider* provider = resources())
            services.registerService(*provider);
    }

    void RenderingRuntime::unregisterServices(EngineServiceRegistry& services)
    {
        services.unregisterService<IResourceProvider>();
        services.unregisterService<UiSystem>();
        services.unregisterService<RenderingRuntime>();
    }

    void RenderingRuntime::afterSceneUnload(EngineServiceRegistry&)
    {
        resetSceneState();
    }

    IResourceProvider* RenderingRuntime::resources() const
    {
        return graphics.getResourceProvider();
    }

    UiSystem* RenderingRuntime::ui() const
    {
        return uiSystem.get();
    }

    void RenderingRuntime::clearUi()
    {
        uiSystem->clear();
    }

    void RenderingRuntime::setUiEnabled(bool enabled)
    {
        uiEnabled = enabled;
        uiSystem->setEnabled(enabled);
    }

    void RenderingRuntime::resetSceneState()
    {
        renderPipeline->resetSceneState();
        modelFrame = {};
    }

    void RenderingRuntime::setVisibilityEnabled(bool enabled)
    {
        renderPipeline->setVisibilityEnabled(enabled);
    }

    void RenderingRuntime::setVisibilityFrozen(bool frozen)
    {
        renderPipeline->setVisibilityFrozen(frozen);
    }

    void RenderingRuntime::dispatchUiInput(const InputBindingRegistry* input,
                                           int                         windowPixelWidth,
                                           int                         windowPixelHeight,
                                           uint64_t                    frameId)
    {
        UiInputFrame frame;
        if (input != nullptr)
        {
            const float width  = std::max(1.0f, static_cast<float>(windowPixelWidth));
            const float height = std::max(1.0f, static_cast<float>(windowPixelHeight));
            frame.pointerX     = std::clamp(static_cast<float>(input->mouseX()) / width, 0.0f, 1.0f);
            frame.pointerY     = std::clamp(static_cast<float>(input->mouseY()) / height, 0.0f, 1.0f);
            const char* primaryAction =
                input->isContextActive("engine.tools") ? "engine.tools_select" : "engine.ui_primary";
            frame.primaryDown               = input->isHeld(primaryAction);
            frame.primaryPressed            = input->isPressed(primaryAction);
            frame.primaryReleased           = input->isReleased(primaryAction);
            frame.keyboardEvents            = input->keyboardEvents();
            frame.cancelPressed             = input->isPressed("engine.ui_cancel");
            frame.navigationUpPressed       = input->isPressed("engine.ui_nav_up");
            frame.navigationDownPressed     = input->isPressed("engine.ui_nav_down");
            frame.navigationLeftPressed     = input->isPressed("engine.ui_nav_left");
            frame.navigationRightPressed    = input->isPressed("engine.ui_nav_right");
            frame.navigationNextPressed     = input->isPressed("engine.ui_nav_next");
            frame.navigationPreviousPressed = input->isPressed("engine.ui_nav_previous");
            frame.navigationSubmitPressed   = input->isPressed("engine.ui_submit");
            frame.scrollX                   = static_cast<float>(input->scrollX());
            frame.scrollY                   = static_cast<float>(input->scrollY());
        }

        uiSystem->dispatchInput(frame, frameId, windowPixelWidth, windowPixelHeight);
    }

} // namespace gts::rendering
