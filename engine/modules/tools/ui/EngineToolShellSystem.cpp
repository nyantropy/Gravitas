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
#include "RegisteredSceneInfo.h"
#include "TimeContext.h"
#include "ToolLaunchPreset.h"
#include "ToolStringUtils.h"
#include "UiFocusManager.h"
#include "UiSystem.h"

namespace gts::tools
{
    EngineToolShellSystem::EngineToolShellSystem(const gts::rendering::RendererExecutionInputs& execution,
                                                 const ToolWorkspace workspace)
        : activeWorkspace(workspace), previewCoordinator(execution)
    {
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

            if (ctx.registeredScenes && ctx.activeSceneName)
            {
                const auto& scenes = *ctx.registeredScenes;
                const auto  active = std::ranges::find(scenes, *ctx.activeSceneName, &RegisteredSceneInfo::id);
                if (active != scenes.end())
                {
                    const size_t index = static_cast<size_t>(active - scenes.begin());
                    sceneOffset = index - index % ScenePageSize;
                }
            }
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

        const auto& capture  = inputCapture.update(ctx.world, ctx);
        const auto& dispatch = ui.dispatchResult();
        if (activeWorkspace == ToolWorkspace::World && capture.pointerOverViewport && capture.primaryPressed &&
            !dispatch.pointerConsumed && !dispatch.keyboardBlocked && !dispatch.navigationBlocked &&
            !dispatch.textInputConsumed)
        {
            // A click in the scene has no widget target to take focus from the toolbar.
            auto&      focus    = ui.focusManager();
            auto&      document = ui.getDocument();
            const auto root     = ui.mountRoot(ui.compositionMount(shellComposition));
            if (document.isDescendantOf(focus.focusedNode(), root))
                focus.clearFocus(document, UiFocusReason::Pointer);
            if (document.isDescendantOf(focus.navigationFocusedNode(), root))
                focus.clearNavigationFocus(UI_PRIMARY_INPUT_DEVICE);
        }

        previewCoordinator.publish(ctx,
                                   activeWorkspace,
                                   shell->particlePreviewImageHandle(),
                                   shell->assetPreviewImageHandle(),
                                   particleSession,
                                   assetSession);
        if (view.previewTexture != previewCoordinator.particleTexture() ||
            view.assetPreviewTexture != previewCoordinator.assetTexture())
        {
            view.previewTexture      = previewCoordinator.particleTexture();
            view.assetPreviewTexture = previewCoordinator.assetTexture();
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
        {
            activeWorkspace = options.workspace;
            status          = workspaceStatus(activeWorkspace);
        }

        if (!options.particleEffect.empty())
        {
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
            activeWorkspace = ToolWorkspace::Assets;
            status          = "ASSET BROWSER";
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

    std::string EngineToolShellSystem::workspaceStatus(ToolWorkspace workspace)
    {
        switch (workspace)
        {
        case ToolWorkspace::World:
            return "WORLD VIEWER";
        case ToolWorkspace::Particles:
            return "PARTICLE EDITOR";
        case ToolWorkspace::Assets:
            return "ASSET BROWSER";
        }
        return "TOOLS";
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
        state.status              = state.visible ? "TOOLS VISIBLE" : "TOOLS HIDDEN";
        setToolsInputContext(ctx, state.visible);
        if (!state.visible)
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
