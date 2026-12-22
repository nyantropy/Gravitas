#include "EngineToolInputCaptureSystem.h"
#include "RenderingControllerContext.h"
#include <algorithm>
#include <cmath>
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineToolInputCaptureComponent.h"
#include "InputBindingRegistry.h"
#include "RenderViewportComponent.h"
#include "ToolDefaultBindings.h"
#include "UiInteraction.h"

namespace gts::tools
{
    void EngineToolInputCaptureSystem::clear(ECSWorld& world)
    {
        ensure(world) = {};
        toolUiPressed = false;
        pointerReady  = false;
    }

    EngineToolInputCaptureComponent EngineToolInputCaptureSystem::update(const EcsControllerContext& ctx,
                                                                         const UiDispatchResult&     dispatch,
                                                                         bool                        worldActive)
    {
        EngineToolInputCaptureComponent capture;

        capture.pointerOverToolUi = dispatch.hovered != UI_INVALID_HANDLE;
        // A cancelled drag still owns the original press until the button comes up.
        toolUiPressed         = dispatch.pressed != UI_INVALID_HANDLE || dispatch.dragActive ||
                                (toolUiPressed && dispatch.primaryDown && !dispatch.primaryPressed);
        capture.toolUiPressed = toolUiPressed;
        capture.keyboardCaptured =
            dispatch.keyboardConsumed || dispatch.navigationConsumed || dispatch.textInputConsumed;
        if (ctx.input && !dispatch.textInputConsumed)
        {
            const double mouseX   = ctx.input->mouseX();
            const double mouseY   = ctx.input->mouseY();
            capture.pointerPixelX = static_cast<float>(mouseX);
            capture.pointerPixelY = static_cast<float>(mouseY);
            capture.pointerDeltaX = pointerReady ? static_cast<float>(mouseX - previousMouseX) : 0.0f;
            capture.pointerDeltaY = pointerReady ? static_cast<float>(mouseY - previousMouseY) : 0.0f;
            previousMouseX        = mouseX;
            previousMouseY        = mouseY;
            pointerReady          = true;
            capture.scrollY       = static_cast<float>(ctx.input->scrollY());

            RenderViewportRect viewport = RenderViewportRect::full(
                std::max(1, static_cast<int>(std::round(gts::rendering::controllerContext(ctx).windowPixelWidth))),
                std::max(1, static_cast<int>(std::round(gts::rendering::controllerContext(ctx).windowPixelHeight))));
            if (ctx.world.hasAny<RenderViewportComponent>())
                viewport = ctx.world.getSingleton<RenderViewportComponent>().sceneViewport;

            capture.pointerOverViewport = viewport.remapPointer(static_cast<float>(mouseX),
                                                                static_cast<float>(mouseY),
                                                                capture.viewportPointerX,
                                                                capture.viewportPointerY);

            using gts::input::defaults::tools::OrbitAction;
            using gts::input::defaults::tools::PanAction;
            capture.primaryDown       = dispatch.primaryDown;
            capture.primaryPressed    = dispatch.primaryPressed;
            capture.primaryReleased   = dispatch.primaryReleased;
            capture.orbitDown         = ctx.input->isHeld(OrbitAction);
            capture.orbitPressed      = ctx.input->isPressed(OrbitAction);
            capture.orbitReleased     = ctx.input->isReleased(OrbitAction);
            capture.panDown           = ctx.input->isHeld(PanAction);
            capture.panPressed        = ctx.input->isPressed(PanAction);
            capture.panReleased       = ctx.input->isReleased(PanAction);
        }
        else
            pointerReady = false;

        // Preview gestures belong only to the active preview, even while the scene camera remains live.
        ensure(ctx.world) = worldActive ? capture : EngineToolInputCaptureComponent{};
        return capture;
    }

    EngineToolInputCaptureComponent& EngineToolInputCaptureSystem::ensure(ECSWorld& world)
    {
        if (!world.hasAny<EngineToolInputCaptureComponent>())
            return world.createSingleton<EngineToolInputCaptureComponent>();
        return world.getSingleton<EngineToolInputCaptureComponent>();
    }
} // namespace gts::tools
