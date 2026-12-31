#include "EngineToolShellSystem.h"
#include "DialoguePreview.h"
#include <algorithm>
#include <exception>
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "AssetBrowserSession.h"
#include "AssetPreviewWorld.h"
#include "DebugDrawSettingsComponent.h"
#include "ColliderComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EditorTheme.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "IUiResourceProvider.h"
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
#include "WorldMarkers.h"
#include "ToolDefaultBindings.h"
#include "ToolLaunchPreset.h"
#include "ToolStringUtils.h"
#include "UiFocusManager.h"
#include "UiSystem.h"
#include "UiSurfaceMetrics.h"

namespace gts::tools
{
    EngineToolShellSystem::EngineToolShellSystem(const ToolPreviewInputs& preview,
                                                 DialogueEditorSession    dialogue,
                                                 MarkerToolCatalog        markers,
                                                 std::filesystem::path    path)
        : layoutPath(std::move(path)), dialogueSession(std::move(dialogue)),
          markerCatalog(std::make_shared<const MarkerToolCatalog>(std::move(markers))), previewCoordinator(preview)
    {
    }

    void EngineToolShellSystem::resetScene(const ToolPreviewInputs& preview)
    {
        // Only owned editor values can cross worlds. Rebuild the preview from the in-memory effect.
        dialogueSession.previewCanvasSize.reset();
        EngineToolShellSystem next(preview, std::move(dialogueSession), *markerCatalog, std::move(layoutPath));
        next.pendingReload          = std::move(pendingReload);
        next.dockSettings           = dockSettings;
        next.layoutLoaded           = layoutLoaded;
        next.activeWorkspace        = activeWorkspace;
        next.editingEffect          = editingEffect;
        next.initialEffectSelection = initialEffectSelection;
        next.particleSession        = std::move(particleSession);
        next.inactiveEffects        = std::move(inactiveEffects);
        next.assetSession           = std::move(assetSession);
        *this                       = std::move(next);
    }

    bool EngineToolShellSystem::updateDialoguePreview(UiSystem& ui, float dt)
    {
        auto& previewSize = dialogueSession.previewCanvasSize;
        if (!previewSize || !shellActive || activeWorkspace != ToolWorkspace::Dialogue)
            return false;
        auto& draft = *dialogueSession.current();
        if (previewSurface == UI_INVALID_SURFACE)
        {
            try
            {
                draft.presentation.validate(draft.document.graph);
                for (const auto& image : dialogueSession.catalog.images)
                    draft.presentation.imagePaths.emplace(image.id, image.path);
                for (const auto& stage : draft.presentation.stages)
                {
                    if (!stage.background.empty() && !draft.presentation.imagePaths.contains(stage.background))
                        throw std::runtime_error("Missing background texture");
                    for (const auto& portrait : stage.portraits)
                        if (!draft.presentation.imagePaths.contains(portrait.image))
                            throw std::runtime_error("Missing portrait texture");
                }
                UiSurfaceDesc desc;
                desc.name             = "dialogue-preview";
                desc.kind             = UiSurfaceKind::Window;
                desc.order            = 2;
                desc.passThroughEmpty = false;
                previewSurface        = ui.createSurface(desc);
                auto controls         = std::make_unique<DialoguePreview>(ui, previewSurface, draft, font);
                previewControls       = ui.mountComposition(previewSurface, std::move(controls));
                ui.setState(shellSurface, ui.getRoot(shellSurface), {.visible = false});
            }
            catch (const std::exception& failure)
            {
                dialogueSession.error = failure.what();
            }
        }
        auto* preview = dynamic_cast<DialoguePreview*>(ui.findComposition(previewControls));
        if (preview && preview->tick(ui, draft, dt))
        {
            ui.updateComposition(previewControls);
            return true;
        }
        draft.focus(draft.selection, *previewSize);
        previewSize.reset();
        return true;
    }

    void EngineToolShellSystem::update(const EcsControllerContext& ctx)
    {
        if (gts::ui::controllerContext(ctx).ui == nullptr)
            return;

        auto& state = ctx.world.getSingleton<EngineToolStateComponent>();
        if (!state.visible)
            return;

        // Scene loading queues a context reset before installing the scene's own bindings.
        if (!shellActive && ctx.input && !ctx.input->isContextActive(gts::input::defaults::tools::Context))
            ctx.input->pushContext(gts::input::defaults::tools::Context);
        shellActive = true;

        if (!fontReady)
        {
            auto*       resources = gts::rendering::controllerContext(ctx).uiResources;
            const auto  path      = GraphicsConstants::ENGINE_RESOURCES + "/" + DefaultEditorTheme.typography.fontAsset;
            const auto* loaded    = resources ? resources->getFont(resources->requestFont(path)) : nullptr;
            if (!loaded)
            {
                state.status = "TOOLS FONT NOT READY";
                return;
            }
            font      = *loaded;
            fontReady = true;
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
            shellComposition = ui.mountComposition(
                shellSurface, std::make_unique<EngineToolShellComposition>(font, dialogueSession), desc);
            shell = dynamic_cast<EngineToolShellComposition*>(ui.findComposition(shellComposition));
        }
        if (shell == nullptr)
        {
            state.status = "TOOLS UI NOT READY";
            return;
        }

        const bool browseAssets = activeWorkspace != ToolWorkspace::Dialogue;

        if (ctx.time)
            listingRefreshSeconds -= ctx.time->unscaledDeltaTime;
        if (listingRefreshSeconds <= 0.f)
        {
            if (browseAssets)
                assetSession.refresh({GtsPaths::getProjectRoot() / "resources/assets",
                                      "resources/assets",
                                      "../resources/assets",
                                      "../../resources/assets"},
                                     activeWorkspace == ToolWorkspace::Assets && !editingEffect,
                                     markerCatalog.get());
            if (activeWorkspace == ToolWorkspace::Dialogue)
                dialogueSession.refresh();
            else
                refreshEffectRows(ctx.world);
            listingRefreshSeconds = 1.0f;
        }

        if (activeWorkspace == ToolWorkspace::Assets && editingEffect)
        {
            if (initialEffectSelection && (particleSession.hasAsset() || !effectRows.empty()))
            {
                if (particleSession.hasAsset() || focusEffect(effectRows.front().id, state.status))
                {
                    particleSession.selectEmitter(initialEffectSelection->emitter);
                    particleSession.selectModule(initialEffectSelection->module);
                    previewCoordinator.resetParticlePreview();
                }
                initialEffectSelection.reset();
            }
            particleSession.clampSelection();
        }

        const bool    worldActive = activeWorkspace == ToolWorkspace::World;
        ToolShellView view;
        view.markerCatalog = markerCatalog;
        view.project       = assetSession.projectIndex();
        if (ctx.input)
        {
            view.additive = ctx.input->isHeld(gts::input::defaults::tools::ExtendSelectionAction);
            view.range    = ctx.input->isHeld(gts::input::defaults::tools::RangeSelectionAction);
        }
        worldEditor.markerCatalog = markerCatalog;
        view.editingEffect        = activeWorkspace == ToolWorkspace::Assets && editingEffect;
        const auto& dispatch      = ui.dispatchResult();
        const auto  capture       = inputCapture.update(ctx, dispatch, worldActive);
        const bool  stageActive   = activeWorkspace == ToolWorkspace::Assets && !editingEffect &&
                                    assetSession.selected() && assetSession.selected()->composition;
        if (activeWorkspace != ToolWorkspace::Dialogue)
        {
            if (!dispatch.modalActive && !dispatch.primaryDown && !dispatch.dragActive &&
                state.pickedPlacementChild == INVALID_ENTITY)
            {
                if (ctx.input && ctx.input->isPressed(gts::input::defaults::tools::ContextMenuAction) &&
                    dispatch.surface == shellSurface)
                {
                    view.contextMenuTarget   = dispatch.hovered;
                    view.contextMenuPosition = {dispatch.pointerX, dispatch.pointerY};
                }
                else if (ctx.input && ctx.input->isPressed(gts::input::defaults::tools::KeyboardMenuAction))
                {
                    view.contextMenuTarget = ui.findSurface(shellSurface)->focusManager().focusedNode();
                    if (const auto* node = ui.findNode(shellSurface, view.contextMenuTarget))
                    {
                        const auto bounds        = node->computedLayout.bounds;
                        view.contextMenuPosition = {bounds.x + bounds.width * .5f, bounds.y + bounds.height};
                    }
                }
                if ((worldActive || stageActive) && ctx.input && !dispatch.keyboardBlocked &&
                    !dispatch.textInputConsumed && !ui.hasTextInputFocus() &&
                    ctx.input->isPressed(gts::input::defaults::tools::DeleteAction))
                {
                    ToolCommand remove(ToolCommandType::RemoveNode);
                    if (stageActive)
                    {
                        remove.boolValue = true;
                        stageCommands.push_back(remove);
                    }
                    else
                    {
                        remove.uintValue = state.selectedEntity.id;
                        worldEditor.execute(ctx, remove, state);
                    }
                }
            }
            if (worldActive)
                worldEditor.updateView(ctx, state, view);
        }
        if (activeWorkspace != ToolWorkspace::Dialogue)
        {
            auto& settings            = debugdraw::ensureSettings(ctx.world);
            view.debugGuidesAvailable = settings.enabled && !view.editingEffect;
            view.overlays             = settings.overlays;
            view.colliderFilter = worldActive
                                      ? settings.colliderFilter(ctx.world, state.selectedEntity)
                                      : debugdraw::ColliderFilter{settings.assetColliders, settings.assetColliders};

            auto& highlight = settings.colliderHighlight;
            if (activeWorkspace == ToolWorkspace::Assets && !editingEffect)
            {
                if (auto* doc = assetSession.selected(); doc && highlight.manifest != doc->manifestPath)
                    highlight = {doc->collider, INVALID_ENTITY, doc->manifestPath};
            }
            if (highlight.shape != 0)
            {
                const auto* asset =
                    activeWorkspace == ToolWorkspace::Assets && !editingEffect ? assetSession.selected() : nullptr;
                const auto  entity      = state.selectedEntity;
                const bool  validAsset  = view.colliderFilter.solids && asset && asset->valid &&
                                          highlight.manifest == asset->manifestPath &&
                                          highlight.shape <= asset->colliders().size();
                const auto* collider    = worldActive && ctx.world.hasComponent<ColliderComponent>(entity)
                                              ? &ctx.world.getComponent<ColliderComponent>(entity)
                                              : nullptr;
                const bool  validEntity = view.canInspect && view.colliderSource != ColliderSource::ReadOnly &&
                                          highlight.entity == entity && collider &&
                                          highlight.shape <= collider->shapes.size() &&
                                          view.colliderFilter.shows(collider->shapes[highlight.shape - 1]);
                if (!view.debugGuidesAvailable || !(validAsset || validEntity))
                    highlight = {};
            }
        }
        std::optional<AssetDocument> placement;
        AssetDrag                    dragging;
        if (dockSettings.projectOpen && dispatch.dragging && !dispatch.dragCancelled && !dispatch.modalActive &&
            dispatch.dragPayload.type == "world.asset")
        {
            const auto& key  = dispatch.dragPayload.label;
            const auto& open = assetSession.openDocuments();
            if (key.starts_with("marker:"))
                dragging.markerType = key.substr(7);
            else if (key == "light:point")
                dragging.pointLight = true;
            else if (key.starts_with("particle:"))
            {
                if (assetSession.files().contains(key))
                    dragging.effectId = key.substr(9);
            }
            else if (key.starts_with("material:"))
            {
                auto* doc = assetSession.selected();
                if (doc && !worldActive && !editingEffect && !doc->surface && !doc->prefab &&
                    dispatch.primaryReleased && capture.pointerOverViewport && !capture.pointerOverToolUi)
                {
                    try
                    {
                        ToolCommand assign(ToolCommandType::AssignSurface);
                        assign.value = key.substr(9);
                        doc->applyCommand(assign, doc->collider, previewCoordinator.assetPlayback(doc).parts);
                    }
                    catch (const std::exception& issue)
                    {
                        doc->editStatus = issue.what();
                    }
                }
            }
            else if (const auto found = open.find(key); found != open.end())
            {
                if (found->second.canPlace())
                    dragging.asset = &found->second;
            }
            else
            {
                const auto& entries = assetSession.assets();
                const auto  saved   = std::ranges::find(entries, key, &ProjectAsset::key);
                if (saved != entries.end() && saved->valid && saved->error.empty())
                    dragging.asset = &placement.emplace(*saved);
            }
        }
        if (worldActive)
        {
            if (view.debugGuidesAvailable)
                view.markers = projectWorldMarkers(ctx, view.overlays, state.selectedEntity);
            worldEditor.updateViewportEditing(ctx, state, dragging);
        }
        const auto* active =
            activeWorkspace == ToolWorkspace::Assets && !editingEffect ? assetSession.selected() : nullptr;
        view.isolated = active && active->composition;
        // Read the timeline and texture from the same frame as the preview pose.
        previewCoordinator.publish(
            ctx,
            activeWorkspace == ToolWorkspace::Assets && !editingEffect ? assetSession.selected() : nullptr,
            capture,
            activeWorkspace == ToolWorkspace::Assets && editingEffect ? &particleSession : nullptr,
            view,
            dragging,
            stageCommands);
        stageCommands.clear();
        fillView(ctx, state, view);
        if (ctx.input && activeWorkspace != ToolWorkspace::Dialogue && !dispatch.modalActive && !dispatch.dragActive &&
            !dispatch.primaryDown && !dispatch.textInputConsumed && !ui.hasTextInputFocus())
        {
            using namespace gts::input::defaults::tools;
            if (ctx.input->isPressed(MaximizeAction))
                view.shortcut = ToolCommandType::ToggleViewport;
            else if (ctx.input->isPressed(UndoAction))
                view.shortcut = ToolCommandType::Undo;
            else if (ctx.input->isPressed(RedoAction))
                view.shortcut = ToolCommandType::Redo;
            else if (ctx.input->isPressed(SaveAction))
                view.shortcut = worldActive || view.isolated ? ToolCommandType::SaveDocument
                                : activeWorkspace == ToolWorkspace::Assets && editingEffect
                                    ? ToolCommandType::SaveParticleEffect
                                    : ToolCommandType::SaveAsset;
            else if (ctx.input->isPressed(NewAction))
                requestCreate = CreatePurpose::Standalone;
            else if (!worldActive && !view.textureSelected && ctx.input->isPressed(SaveAsAction))
                view.shortcut = activeWorkspace == ToolWorkspace::Assets && editingEffect
                                    ? ToolCommandType::SaveParticleEffectAs
                                    : ToolCommandType::SaveModelAs;
            else if (!worldActive && ctx.input->isPressed(CloseAction))
                view.shortcut = ToolCommandType::CloseDocument;
            else if (!worldActive && ctx.input->isPressed(NextAction))
                view.shortcut = ToolCommandType::SelectAsset;
        }
        if (requestCreate && view.maximized)
            maximized = false;
        else if (const auto purpose = std::exchange(requestCreate, std::nullopt))
        {
            view.shortcut      = ToolCommandType::RequestCreate;
            view.createPurpose = *purpose;
            view.pivots        = std::move(pivotChoices);
        }
        shell->setView(std::move(view));
        ui.updateComposition(shellComposition);

        // Context changes reset held actions. Let the original press reach its release first.
        if (ctx.input && !dispatch.primaryDown)
        {
            const auto  navigation = gts::input::defaults::tools::NavigationContext;
            const auto& focus      = ui.findSurface(shellSurface)->focusManager();
            const bool  focused    = focus.focusedNode() != UI_INVALID_HANDLE;
            const bool  active     = ctx.input->isContextActive(navigation);
            if (focused && !active)
                ctx.input->pushContext(navigation);
            else if (!focused && active)
                ctx.input->popContext(navigation);
        }
    }

    void EngineToolShellSystem::shutdown()
    {
        if (shellActive)
            previewCoordinator.destroy();
    }

    std::string EngineToolShellSystem::applyStartupOptions(const ToolStartupOptions& options)
    {
        std::string status;
        listingRefreshSeconds = 0;
        if (options.hasWorkspace)
            activeWorkspace = options.workspace;
        if (!options.assetKey.empty())
        {
            activeWorkspace = ToolWorkspace::Assets;
            editingEffect   = options.assetKey.starts_with("particle:");
            if (!editingEffect)
                assetSession.select(options.assetKey);
            else
            {
                initialEffectSelection = EffectSelection{options.hasSelectedEmitter ? options.selectedEmitter : 0,
                                                         options.hasSelectedModule ? options.selectedModule : 0};
                if (options.assetKey != "particle:*")
                {
                    assetSession.refresh({GtsPaths::getProjectRoot() / "resources/assets"}, false, markerCatalog.get());
                    if (!focusEffect(options.assetKey, status))
                        initialEffectSelection.reset();
                }
            }
        }
        return status;
    }

    void EngineToolShellSystem::prepare(const EcsControllerContext& ctx, EngineToolStateComponent& state)
    {
        const uint64_t frame  = ctx.time == nullptr ? 0u : ctx.time->frame;
        const bool     toggle = ctx.input && ctx.input->isPressed(gts::input::defaults::tools::ToggleAction);
        if (toggle && lastVisibilityToggleFrame != frame)
        {
            lastVisibilityToggleFrame = frame;
            state.visible             = !state.visible;
            maximized                 = false;
            state.status.clear();
            if (state.visible)
            {
                if (activeWorkspace == ToolWorkspace::World)
                    worldEditor.restoreLayout(ctx, state);
                activeWorkspace = ToolWorkspace::World;
            }
        }

        auto& ui = *gts::ui::controllerContext(ctx).ui;
        if (state.visible && shellSurface == UI_INVALID_SURFACE)
        {
            UiSurfaceDesc desc;
            desc.name             = "editor";
            desc.kind             = UiSurfaceKind::Window;
            desc.order            = 1;
            desc.passThroughEmpty = true;
            shellSurface          = ui.createSurface(desc);
        }
        if (previewSurface != UI_INVALID_SURFACE &&
            (!state.visible || !dialogueSession.previewCanvasSize || activeWorkspace != ToolWorkspace::Dialogue))
        {
            ui.destroySurface(previewSurface);
            ui.setState(
                shellSurface, ui.getRoot(shellSurface), {.visible = true, .enabled = true, .interactable = false});
            previewSurface  = UI_INVALID_SURFACE;
            previewControls = UI_INVALID_COMPOSITION;
            dialogueSession.previewCanvasSize.reset();
        }
        if (!state.visible && shellSurface != UI_INVALID_SURFACE)
        {
            if (ctx.input)
            {
                if (ctx.input->isContextActive(gts::input::defaults::tools::NavigationContext))
                    ctx.input->popContext(gts::input::defaults::tools::NavigationContext);
                ctx.input->popContext(gts::input::defaults::tools::Context);
            }
            gts::debugdraw::ensureSettings(ctx.world).resetGuides();
            worldEditor.leaveWorld(ctx.world);
            inputCapture.clear(ctx.world);
            previewCoordinator.clear(ctx.world);
            previewCoordinator.destroy();
            ui.destroySurface(shellSurface);
            shellSurface     = UI_INVALID_SURFACE;
            shellComposition = UI_INVALID_COMPOSITION;
            shellActive      = false;
        }
        if (state.visible && !layoutLoaded)
        {
            layoutLoaded = true;
            try
            {
                dockSettings.load(layoutPath);
            }
            catch (const std::exception& error)
            {
                state.status = "Cannot load layout: " + std::string(error.what());
            }
        }
        publishWorkspace(ctx, state.visible);
    }

    void EngineToolShellSystem::publishWorkspace(const EcsControllerContext& ctx, bool active)
    {
        const auto& window = gts::rendering::controllerContext(ctx).window;
        const auto* asset =
            active && activeWorkspace == ToolWorkspace::Assets && !editingEffect ? assetSession.selected() : nullptr;
        const bool left = activeWorkspace == ToolWorkspace::World || editingEffect || (asset && asset->composition);
        publishEngineToolWorkspace(ctx.world,
                                   UiSurfaceMetrics(window.width, window.height),
                                   active,
                                   activeWorkspace,
                                   dockSettings,
                                   left,
                                   maximized);
    }

} // namespace gts::tools
