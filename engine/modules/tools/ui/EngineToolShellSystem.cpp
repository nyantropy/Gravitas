#include "EngineToolShellSystem.h"
#include "ParticleEffectRegistry.h"
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "AssetBrowserSession.h"
#include "DebugDrawSettingsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "IResourceProvider.h"
#include "EngineToolShellComposition.h"
#include "EngineToolStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "GraphicsConstants.h"
#include "GtsPaths.h"
#include "InputBindingRegistry.h"
#include "ParticleEditorSession.h"
#include "ParticleEffectAsset.h"
#include "ParticleEmitterComponent.h"
#include "ParticleModuleAuthoring.h"
#include "TimeContext.h"
#include "ToolDefaultBindings.h"
#include "ToolLaunchPreset.h"
#include "ToolStringUtils.h"
#include "UiFocusManager.h"
#include "UiSystem.h"

namespace gts::tools
{
    EngineToolShellSystem::EngineToolShellSystem(const gts::rendering::RendererExecutionInputs& execution)
        : previewCoordinator(execution)
    {
    }

    void EngineToolShellSystem::resetScene(const gts::rendering::RendererExecutionInputs& execution)
    {
        // Only owned editor values can cross worlds. Rebuild the preview from the in-memory effect.
        EngineToolShellSystem next(execution);
        next.activeWorkspace = activeWorkspace;
        next.particleSession = std::move(particleSession);
        *this                = std::move(next);
    }

    void EngineToolShellSystem::update(const EcsControllerContext& ctx)
    {
        if (gts::ui::controllerContext(ctx).ui == nullptr)
            return;

        EngineToolStateComponent& state = ensureState(ctx.world);

        processVisibilityToggle(ctx, state);

        if (!state.visible)
        {
            deactivate(ctx);
            return;
        }

        setToolsInputContext(ctx, true);

        EngineToolWorkspaceComponent workspace = publishWorkspace(ctx, true);

        if (!fontReady && gts::rendering::controllerContext(ctx).resources != nullptr)
        {
            if (!tryLoadFont(ctx, "resources/fonts/editor_sans.font.json"))
                tryLoadFont(ctx, GraphicsConstants::ENGINE_RESOURCES + "/" + DefaultEditorTheme.typography.fontAsset);
        }
        if (!fontReady)
        {
            state.status = "TOOLS FONT NOT READY";
            return;
        }

        UiSystem&                   ui    = *gts::ui::controllerContext(ctx).ui;
        EngineToolShellComposition* shell = nullptr;
        if (shellComposition != UI_INVALID_COMPOSITION)
        {
            shell = dynamic_cast<EngineToolShellComposition*>(ui.findComposition(shellComposition));
            if (!shell)
                shellComposition = UI_INVALID_COMPOSITION;
        }
        if (!shell)
        {
            UiMountDesc desc;
            desc.name        = "engine-tool-shell";
            shellComposition = ui.mountComposition(std::make_unique<EngineToolShellComposition>(font), desc);
            shell            = dynamic_cast<EngineToolShellComposition*>(ui.findComposition(shellComposition));
        }
        if (shell == nullptr)
        {
            state.status = "TOOLS UI NOT READY";
            return;
        }

        const ToolWorkspace workspaceBeforeCommands = activeWorkspace;
        processCommands(ctx, state, *shell);
        if (activeWorkspace != workspaceBeforeCommands)
            workspace = publishWorkspace(ctx, true);
        if (activeWorkspace == ToolWorkspace::Particles)
            previewCoordinator.syncParticle(ctx, particleSession);

        ToolShellView view = buildView(ctx, state, workspace);
        shell->setView(view);
        ui.updateComposition(shellComposition);

        const bool  worldActive = activeWorkspace == ToolWorkspace::World;
        const auto& dispatch    = ui.dispatchResult();
        const auto  capture     = inputCapture.update(ctx, dispatch, worldActive);
        auto&       focus       = ui.focusManager();
        auto&       document    = ui.getDocument();
        const auto  root     = ui.mountRoot(ui.compositionMount(shellComposition));
        if (worldActive && capture.pointerOverViewport && capture.primaryPressed && !dispatch.pointerConsumed &&
            !dispatch.keyboardBlocked && !dispatch.navigationBlocked && !dispatch.textInputConsumed)
        {
            // A click in the scene has no widget target to take focus from the toolbar.
            if (document.isDescendantOf(focus.focusedNode(), root))
                focus.clearFocus(document, UiFocusReason::Pointer);
            if (document.isDescendantOf(focus.navigationFocusedNode(), root))
                focus.clearNavigationFocus(UI_PRIMARY_INPUT_DEVICE);
        }
        if (ctx.input)
        {
            const auto navigation = gts::input::defaults::tools::NavigationContext;
            const bool focused    = document.isDescendantOf(focus.focusedNode(), root);
            const bool active     = ctx.input->isContextActive(navigation);
            if (focused && !active)
                ctx.input->pushContext(navigation);
            else if (!focused && active)
                ctx.input->popContext(navigation);
        }

        previewCoordinator.publish(
            ctx, activeWorkspace, shell->previewImageHandle(), capture, particleSession, assetSession);
        if (view.previewTexture != previewCoordinator.texture())
        {
            view.previewTexture = previewCoordinator.texture();
            shell->setView(view);
            ui.updateComposition(shellComposition);
        }
    }

    void EngineToolShellSystem::prepareVisibility(const EcsControllerContext& ctx)
    {
        EngineToolStateComponent& state = ensureState(ctx.world);

        processVisibilityToggle(ctx, state);
    }

    void EngineToolShellSystem::shutdown()
    {
        previewCoordinator.destroy();
    }

    ToolWorkspace EngineToolShellSystem::currentWorkspace() const
    {
        return activeWorkspace;
    }

    std::string EngineToolShellSystem::applyStartupOptions(const ToolStartupOptions& options)
    {
        std::string status;
        bool        previewNeedsReset = false;

        if (options.hasWorkspace)
            activeWorkspace = options.workspace;

        if (!options.particleEffect.empty())
        {
            if (!options.hasWorkspace)
                activeWorkspace = ToolWorkspace::Particles;
            if (particleSession.open(options.particleEffect, status, true, false))
                previewNeedsReset = true;
        }

        if (options.hasSelectedEmitter)
        {
            particleSession.selectEmitter(options.selectedEmitter);
            previewNeedsReset = true;
        }

        if (options.hasSelectedModule)
        {
            particleSession.selectModule(options.selectedModule);
            previewNeedsReset = true;
        }

        if (!options.assetManifest.empty())
        {
            assetSession.select(options.assetManifest);
            if (!options.hasWorkspace)
                activeWorkspace = ToolWorkspace::Assets;
        }

        if (previewNeedsReset)
            previewCoordinator.resetParticlePreview();

        return status;
    }

    EngineToolStateComponent& EngineToolShellSystem::ensureState(ECSWorld& world)
    {
        if (!world.hasAny<EngineToolStateComponent>())
            return world.createSingleton<EngineToolStateComponent>();
        return world.getSingleton<EngineToolStateComponent>();
    }

    void EngineToolShellSystem::processVisibilityToggle(const EcsControllerContext& ctx,
                                                        EngineToolStateComponent&   state)
    {
        if (ctx.input == nullptr || !ctx.input->isPressed("engine.tools_toggle"))
            return;

        const uint64_t frame = ctx.time == nullptr ? 0u : ctx.time->frame;
        if (lastVisibilityToggleFrame == frame)
            return;

        lastVisibilityToggleFrame = frame;
        state.visible             = !state.visible;
        state.status.clear();
        setToolsInputContext(ctx, state.visible);
        if (state.visible)
            activeWorkspace = ToolWorkspace::World;
        else
        {
            gts::debugdraw::ensureSettings(ctx.world).showCameras = false;
            deactivate(ctx);
        }
    }

    void EngineToolShellSystem::deactivate(const EcsControllerContext& ctx)
    {

        setToolsInputContext(ctx, false);
        inputCapture.clear(ctx.world);
        previewCoordinator.clear(ctx.world);
        previewCoordinator.destroy();
        if (auto* ui = gts::ui::controllerContext(ctx).ui; ui && shellComposition != UI_INVALID_COMPOSITION)
        {
            ui->destroyComposition(shellComposition);
            shellComposition = UI_INVALID_COMPOSITION;
        }
        publishWorkspace(ctx, false);
    }

    void EngineToolShellSystem::setToolsInputContext(const EcsControllerContext& ctx, bool enabled)
    {
        if (ctx.input == nullptr)
            return;

        if (enabled)
        {
            if (!toolsContextRequested && !ctx.input->isContextActive(EngineToolInputCaptureSystem::ContextName))
                ctx.input->pushContext(EngineToolInputCaptureSystem::ContextName);
            toolsContextRequested = true;
            return;
        }

        if (ctx.input->isContextActive(gts::input::defaults::tools::NavigationContext))
            ctx.input->popContext(gts::input::defaults::tools::NavigationContext);
        if (toolsContextRequested || ctx.input->isContextActive(EngineToolInputCaptureSystem::ContextName))
            ctx.input->popContext(EngineToolInputCaptureSystem::ContextName);
        toolsContextRequested = false;
    }

    EngineToolWorkspaceComponent& EngineToolShellSystem::publishWorkspace(const EcsControllerContext& ctx, bool active)
    {
        const int width =
            std::max(1, static_cast<int>(std::round(gts::rendering::controllerContext(ctx).windowPixelWidth)));
        const int height =
            std::max(1, static_cast<int>(std::round(gts::rendering::controllerContext(ctx).windowPixelHeight)));
        return publishEngineToolWorkspace(ctx.world, width, height, active, activeWorkspace);
    }

    bool EngineToolShellSystem::tryLoadFont(const EcsControllerContext& ctx, const std::string& path)
    {
        if (gts::rendering::controllerContext(ctx).resources == nullptr || path.empty())
            return false;

        const font_id_type fontID     = gts::rendering::controllerContext(ctx).resources->requestFont(path);
        const BitmapFont*  loadedFont = gts::rendering::controllerContext(ctx).resources->getFont(fontID);
        if (loadedFont == nullptr)
            return false;

        font      = *loadedFont;
        fontReady = true;
        return true;
    }

} // namespace gts::tools
