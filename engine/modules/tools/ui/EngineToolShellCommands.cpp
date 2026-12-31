#include "EngineToolShellSystem.h"
#include "PrefabSelection.h"
#include "ProjectImport.h"
#include "NodeInspector.h"
#include <sstream>
#include <iomanip>
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "AssetBrowserSession.h"
#include "GtsPaths.h"
#include "AssetPreviewWorld.h"
#include "DebugDrawSettingsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "EngineToolShellComposition.h"
#include "EngineToolStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "Entity.h"
#include "GraphicsConstants.h"

#include "InputBindingRegistry.h"
#include "ParticleEditorSession.h"
#include "ParticleEffectAsset.h"
#include "ParticleEmitterComponent.h"
#include "ParticleModuleAuthoring.h"
#include "RegisteredSceneInfo.h"
#include "TimeContext.h"
#include "ToolLaunchPreset.h"
#include "ToolStringUtils.h"
#include "UiSystem.h"

namespace gts::tools
{
    void EngineToolShellSystem::activateEffect(ParticleEditorSession effect)
    {
        if (particleSession.hasAsset())
            inactiveEffects.emplace("particle:" + particleSession.asset().id, std::move(particleSession));
        particleSession = std::move(effect);
    }

    bool EngineToolShellSystem::focusEffect(const std::string& key, std::string& status)
    {
        if (particleSession.hasAsset() && key == "particle:" + particleSession.asset().id)
            return true;
        if (auto existing = inactiveEffects.extract(key); existing)
            activateEffect(std::move(existing.mapped()));
        else
        {
            const auto& project = assetSession.files();
            std::string path;
            if (project.contains(key))
                path = project.at(key).generic_string();
            else if (runtimeEffectPaths.contains(key))
                path = runtimeEffectPaths.at(key);
            else
            {
                status = "Effect unavailable: " + key;
                return false;
            }
            ParticleEditorSession next;
            if (!next.open(path, status))
                return false;
            if (key != "particle:" + next.asset().id)
            {
                status = "Effect changed. Refresh Project.";
                return false;
            }
            activateEffect(std::move(next));
        }
        return true;
    }

    void EngineToolShellSystem::returnFromEffect(const EcsControllerContext& ctx,
                                                 EngineToolStateComponent&   state,
                                                 bool                        saved)
    {
        const auto& effectId = particleSession.asset().id;
        ToolCommand attach(ToolCommandType::AttachEffect);
        attach.value       = effectId;
        attach.target.name = particleSession.asset().metadata.name;
        if (saved)
        {
            assetSession.refresh({GtsPaths::getProjectRoot() / "resources/assets"}, false, markerCatalog.get());
            listingRefreshSeconds = 0;
        }
        for (const auto& [key, asset] : assetSession.openDocuments())
        {
            if (!asset.composition || !asset.composition->effectTargets.contains(effectId))
                continue;
            editingEffect   = false;
            activeWorkspace = ToolWorkspace::Assets;
            assetSession.select(key);
            if (saved)
                stageCommands.push_back(attach);
            else
                asset.composition->effectTargets.erase(effectId);
            return;
        }
        const auto doc = worldEditor.currentDocument();
        if (doc->effectTargets.contains(effectId))
        {
            editingEffect   = false;
            activeWorkspace = ToolWorkspace::World;
            if (saved)
            {
                worldEditor.execute(ctx, attach, state);
            }
            else
                doc->effectTargets.erase(effectId);
        }
    }

    bool EngineToolShellSystem::applyCommands(const EcsControllerContext& ctx)
    {
        if (shellSurface == UI_INVALID_SURFACE)
            return false;

        auto& state = ctx.world.getSingleton<EngineToolStateComponent>();
        if (auto reload = std::exchange(pendingReload, std::nullopt))
        {
            try
            {
                worldEditor.reopen(ctx, state, *reload);
            }
            catch (const std::exception& error)
            {
                state.status = error.what();
            }
        }
        if (activeWorkspace == ToolWorkspace::World)
            worldEditor.syncScene(ctx.world, state);
        auto& ui    = *gts::ui::controllerContext(ctx).ui;
        auto* shell = dynamic_cast<EngineToolShellComposition*>(ui.findComposition(shellComposition));
        if (!shell)
            return false;

        // A direct launch into Assets has no published scene camera until World runs.
        if (std::exchange(pendingAssetPlacement, false) && activeWorkspace == ToolWorkspace::World)
        {
            if (const auto* asset = assetSession.selected())
                worldEditor.placeAsset(ctx, state, *asset);
        }

        const auto previous  = activeWorkspace;
        auto* inspectedAsset = previous == ToolWorkspace::Assets && !editingEffect ? assetSession.selected() : nullptr;
        for (const ToolCommand& command : shell->consumeCommands())
        {
            if (command.uintValue == NodeInspector::CreateEffectOption &&
                (command.type == ToolCommandType::AddNode ||
                 (command.type == ToolCommandType::EditSource && command.value == "attach")))
            {
                requestCreate = CreatePurpose::AttachEffect;
                continue;
            }
            worldEditor.finishStroke(ctx.world);
            switch (command.type)
            {
            case ToolCommandType::SetWorkspace:
                activeWorkspace = command.workspace;
                maximized       = false;
                if (activeWorkspace == ToolWorkspace::World && previous != ToolWorkspace::World)
                {
                    const auto doc = worldEditor.currentDocument();
                    if (!doc->path.empty())
                        worldEditor.restoreLayout(ctx, state);
                    worldEditor.syncScene(ctx.world, state);
                }
                if (activeWorkspace == ToolWorkspace::Assets && previous == ToolWorkspace::World)
                {
                    const auto doc = worldEditor.currentDocument();
                    if (!doc->path.empty())
                    {
                        assetSession.openComposition(doc);
                        editingEffect = false;
                    }
                }
                if (activeWorkspace == ToolWorkspace::Assets)
                    previewCoordinator.resetAssetPreview();
                state.status.clear();
                break;

            case ToolCommandType::ToggleViewport:
                maximized = !maximized;
                break;
            case ToolCommandType::ResizePane:
            case ToolCommandType::ToggleProject:
                if (command.type == ToolCommandType::ToggleProject)
                    dockSettings.projectOpen = !dockSettings.projectOpen;
                else
                {
                    dockSettings.pixels.at(command.index) = static_cast<int>(command.floatValue);
                    if (!command.boolValue)
                        break;
                }
                try
                {
                    dockSettings.save(layoutPath);
                }
                catch (const std::exception& error)
                {
                    state.status = "Cannot save layout: " + std::string(error.what());
                }
                break;

            case ToolCommandType::EditPrefab:
                if (inspectedAsset && inspectedAsset->prefab)
                {
                    try
                    {
                        const auto live = worldEditor.currentDocument();
                        if (live->dirty() && live != inspectedAsset->composition)
                            throw std::runtime_error("Save the current World document before editing another in place");
                        worldEditor.mount(ctx, state, inspectedAsset->composition, true);
                        activeWorkspace = ToolWorkspace::World;
                    }
                    catch (const std::exception& failure)
                    {
                        inspectedAsset->editStatus = failure.what();
                    }
                }
                break;
            case ToolCommandType::PlaceAsset:
                if (const auto* asset = assetSession.selected(); asset && asset->canPlace())
                {
                    pendingAssetPlacement = true;
                    activeWorkspace       = ToolWorkspace::World;
                }
                break;

            case ToolCommandType::Unpack:
            case ToolCommandType::SaveSelection:
            case ToolCommandType::AttachEffect:
            case ToolCommandType::EditMarker:
            case ToolCommandType::AddNode:
            case ToolCommandType::GroupNode:
            case ToolCommandType::DuplicateNode:
            case ToolCommandType::RenameDocument:
            case ToolCommandType::RenameNode:
            case ToolCommandType::ReparentNode:
            case ToolCommandType::SetLocalTransform:
            case ToolCommandType::NameAttachment:
            case ToolCommandType::EditSource:
            case ToolCommandType::SetColliderSource:
            case ToolCommandType::SelectEntity:
            case ToolCommandType::ToggleObject:
            case ToolCommandType::FilterHierarchy:
            case ToolCommandType::HierarchyPage:
            case ToolCommandType::FrameSelection:
            case ToolCommandType::SetGizmoMode:
            case ToolCommandType::ToggleSnap:
            case ToolCommandType::RemoveNode:
            case ToolCommandType::SaveDocument:
            case ToolCommandType::LoadDocument:
                if (command.type == ToolCommandType::SaveDocument && previous == ToolWorkspace::World &&
                    worldEditor.currentDocument()->path.empty())
                {
                    requestCreate = CreatePurpose::SaveWorld;
                    break;
                }
                if (inspectedAsset && inspectedAsset->composition)
                {
                    stageCommands.push_back(command);
                    if (command.type == ToolCommandType::SaveDocument || command.type == ToolCommandType::SaveSelection)
                        listingRefreshSeconds = 0;
                }
                else
                    worldEditor.execute(ctx, command, state);
                break;

            case ToolCommandType::CloseDocument:
                if (previous == ToolWorkspace::Assets && editingEffect)
                {
                    if (command.boolValue && !particleSession.save(state.status))
                        break;
                    returnFromEffect(ctx, state, command.boolValue);
                    particleSession = {};
                    initialEffectSelection.reset();
                }
                else if (inspectedAsset && inspectedAsset == assetSession.selected())
                {
                    try
                    {
                        if (inspectedAsset->composition)
                        {
                            if (command.boolValue)
                                inspectedAsset->composition->save(*markerCatalog);
                            else if (inspectedAsset->dirty() &&
                                     inspectedAsset->composition == worldEditor.currentDocument())
                                worldEditor.discardDocument(ctx, state);
                        }
                        else if (command.boolValue)
                            inspectedAsset->applyCommand(ToolCommandType::SaveAsset,
                                                         inspectedAsset->collider,
                                                         previewCoordinator.assetPlayback(inspectedAsset).parts);
                        if (inspectedAsset->surface && command.boolValue)
                            previewCoordinator.resetAssetPreview(true);
                        if (!command.boolValue || !inspectedAsset->dirty())
                        {
                            const auto id = inspectedAsset->surface ? inspectedAsset->surface->id : "";
                            assetSession.close();
                            inspectedAsset = nullptr;
                            if (!id.empty())
                                assetSession.finishSurface(id, command.boolValue);
                        }
                    }
                    catch (const std::exception& failure)
                    {
                        if (auto* active = assetSession.selected())
                            active->editStatus = failure.what();
                    }
                }
                break;
            case ToolCommandType::EditCollider:
            case ToolCommandType::Undo:
            case ToolCommandType::Redo:
                if (inspectedAsset && inspectedAsset->composition)
                {
                    stageCommands.push_back(command);
                    break;
                }
                if (previous == ToolWorkspace::Assets && editingEffect)
                {
                    if (particleSession.undo(command.type == ToolCommandType::Redo))
                        previewCoordinator.resetParticlePreview();
                    break;
                }
                if (previous == ToolWorkspace::World)
                {
                    worldEditor.execute(ctx, command, state);
                    break;
                }
                [[fallthrough]];
            case ToolCommandType::SelectAppearance:
            case ToolCommandType::PreviewColor:
            case ToolCommandType::SelectMaterial:
            case ToolCommandType::NewAppearance:
            case ToolCommandType::DuplicateAppearance:
            case ToolCommandType::RenameAppearance:
            case ToolCommandType::DeleteAppearance:
            case ToolCommandType::SetAppearanceColor:
            case ToolCommandType::AssignSurface:
            case ToolCommandType::EditTexture:
            case ToolCommandType::EditSurface:
            case ToolCommandType::PreviewSurface:
            case ToolCommandType::SetMaterialColor:
            case ToolCommandType::SetPartVisible:
            case ToolCommandType::SetMaterialVisible:
            case ToolCommandType::ResetVisibility:
            case ToolCommandType::SaveModelAs:
            case ToolCommandType::SaveAsset:
            case ToolCommandType::RevertAsset:
            {
                if (!inspectedAsset || inspectedAsset->prefab || inspectedAsset != assetSession.selected())
                    break;
                auto& asset     = *inspectedAsset;
                auto& highlight = debugdraw::ensureSettings(ctx.world).colliderHighlight;
                try
                {
                    if (command.type == ToolCommandType::RevertAsset && command.boolValue)
                        asset.applyCommand(ToolCommandType::SaveAsset,
                                           highlight.shape,
                                           previewCoordinator.assetPlayback(&asset).parts);
                    const auto selection =
                        asset.applyCommand(command, highlight.shape, previewCoordinator.assetPlayback(&asset).parts);
                    listingRefreshSeconds = 0;
                    if (asset.surface)
                        previewCoordinator.resetAssetPreview(command.type == ToolCommandType::SaveAsset);
                    asset.collider = selection;
                    highlight      = {selection, INVALID_ENTITY, asset.manifestPath};
                    if (asset.surface && command.type == ToolCommandType::SaveAsset && !asset.dirty())
                        assetSession.finishSurface(asset.surface->id, true);
                }
                catch (const std::exception& error)
                {
                    asset.editStatus = error.what();
                }
                break;
            }

            case ToolCommandType::ToggleOverlay:
            {
                auto& settings = gts::debugdraw::ensureSettings(ctx.world);
                settings.overlays.flip(command.index);
                break;
            }

            case ToolCommandType::ToggleAssetColliders:
            {
                auto& settings             = debugdraw::ensureSettings(ctx.world);
                settings.assetColliders    = !settings.assetColliders;
                settings.colliderHighlight = {};
                break;
            }

            case ToolCommandType::HighlightCollider:
            {
                auto& highlight = debugdraw::ensureSettings(ctx.world).colliderHighlight;
                if (inspectedAsset)
                    inspectedAsset->collider = command.uintValue;
                highlight = {};
                if (command.uintValue == 0)
                    break;
                highlight.shape = command.uintValue;
                if (command.workspace == ToolWorkspace::Assets)
                    highlight.manifest = command.value;
                else
                    highlight.entity = Entity{static_cast<EntityId>(command.index)};
                break;
            }

            case ToolCommandType::ReloadScene:
                try
                {
                    pendingReload = worldEditor.requestReload(ctx, state.selectedEntity);
                }
                catch (const std::exception& error)
                {
                    state.status = error.what();
                }
                break;

            case ToolCommandType::LoadScene:
            {
                const std::string activeScene = ctx.activeSceneName == nullptr ? "" : *ctx.activeSceneName;
                if (command.value.empty() || command.value == activeScene)
                    state.status = "SCENE ACTIVE";
                else if (ctx.engineCommands == nullptr)
                    state.status = "NO SCENE COMMANDS";
                else
                {
                    ctx.engineCommands->requestChangeScene(command.value);
                    state.status = "LOADING " + command.value;
                }
            }
            break;

            case ToolCommandType::OpenParticleEffect:
                if (focusEffect(command.value, state.status))
                {
                    activeWorkspace = ToolWorkspace::Assets;
                    editingEffect   = true;
                    previewCoordinator.resetParticlePreview();
                }
                break;

            case ToolCommandType::FilterAssets:
                assetSession.setFilter(command.value);
                break;

            case ToolCommandType::SelectAsset:
                editingEffect = false;
                if (previous == ToolWorkspace::World && !worldEditor.currentDocument()->path.empty())
                    assetSession.openComposition(worldEditor.currentDocument());
                assetSession.select(command.value);
                activeWorkspace = ToolWorkspace::Assets;
                previewCoordinator.resetAssetPreview();
                break;

            case ToolCommandType::ShowAssetCloth:
            case ToolCommandType::SetAssetClothView:
            case ToolCommandType::ShiftAssetCloth:
            case ToolCommandType::EnableAssetCloth:
            case ToolCommandType::ResetAssetCloth:
            case ToolCommandType::TuneAssetCloth:
            case ToolCommandType::SelectAssetClip:
            case ToolCommandType::ToggleAssetPlayback:
            case ToolCommandType::StepAssetPreview:
            case ToolCommandType::SeekAssetPreview:
                if (activeWorkspace == ToolWorkspace::Assets)
                    previewCoordinator.applyAssetCommand(ctx.world, assetSession.selected(), command);
                break;

            case ToolCommandType::RequestCreate:
                if (command.target.purpose == CreatePurpose::Extract)
                {
                    try
                    {
                        const auto parent =
                            inspectedAsset ? inspectedAsset->composition : worldEditor.currentDocument();
                        if (!parent)
                            throw std::runtime_error("Select objects first");
                        PrefabSelection selected(*parent,
                                                 assets::AssetCatalog(GtsPaths::getProjectRoot() / "resources"));
                        pivotChoices.clear();
                        constexpr const char* labels[] = {"Bottom center", "Selection center", "Active object"};
                        for (uint32_t i = selected.marker ? 2 : 0; i < 3; ++i)
                        {
                            const auto         p = selected.pivots[i];
                            std::ostringstream text;
                            text << labels[i] << "   (" << std::fixed << std::setprecision(2) << p.x << ", " << p.y
                                 << ", " << p.z << ")";
                            pivotChoices.push_back({i, text.str()});
                        }
                    }
                    catch (const std::exception& error)
                    {
                        if (inspectedAsset)
                            inspectedAsset->editStatus = error.what();
                        else
                            state.status = error.what();
                        break;
                    }
                }
                requestCreate = command.target.purpose;
                break;
            case ToolCommandType::CreateResource:
            case ToolCommandType::SaveParticleEffectAs:
            {
                try
                {
                    ParticleEditorSession next;
                    if (command.type == ToolCommandType::SaveParticleEffectAs)
                    {
                        next = particleSession;
                        if (!next.saveAs(command.value, state.status))
                            break;
                    }
                    else
                    {
                        const auto& target = command.target;
                        if (target.type == ResourceType::Model || target.type == ResourceType::Texture)
                        {
                            const auto root    = GtsPaths::getProjectRoot() / "resources";
                            const bool replace = target.purpose == CreatePurpose::Reimport;
                            if (target.type == ResourceType::Model)
                            {
                                const auto id = replace && inspectedAsset ? inspectedAsset->manifest.id : target.id;
                                importResource(target, inspectedAsset);
                                if (replace)
                                    assetSession.close();
                                assetSession.refresh({root / "assets"}, false, markerCatalog.get());
                                assetSession.select("model:" + id);
                                activeWorkspace = ToolWorkspace::Assets;
                                editingEffect   = false;
                                previewCoordinator.resetAssetPreview(true);
                                if (auto* doc = assetSession.selected())
                                    doc->editStatus = replace ? "Source replaced. Restart to refresh cached geometry."
                                                              : "Imported " + target.name;
                            }
                            else
                            {
                                const auto relative = target.destination().lexically_relative(root);
                                importResource(target, nullptr);

                                state.status = "Imported " + relative.generic_string();
                                if (inspectedAsset)
                                    inspectedAsset->editStatus = state.status;
                            }
                            listingRefreshSeconds = 0;
                            break;
                        }
                        const auto path = target.destination();
                        if (target.purpose == CreatePurpose::SaveWorld)
                        {
                            auto current       = worldEditor.currentDocument();
                            auto saved         = *current;
                            saved.path         = path;
                            saved.definitionId = target.id;
                            saved.content.name = target.name;
                            saved.save(*markerCatalog);
                            *current = std::move(saved);
                            worldEditor.restoreLayout(ctx, state);
                            state.status          = "Saved " + path.filename().string();
                            listingRefreshSeconds = 0;
                            break;
                        }
                        if (target.type == ResourceType::Folder)
                        {
                            if (!std::filesystem::create_directories(path))
                                throw std::runtime_error("Folder already exists");
                            state.status = "Created " + path.generic_string();
                            break;
                        }
                        if (target.type == ResourceType::Material)
                        {
                            assets::MaterialResource surface;
                            const bool               copy = target.purpose == CreatePurpose::CopyMaterial;
                            if (copy)
                                surface = inspectedAsset->currentSurface();
                            surface.id          = target.id;
                            surface.displayName = target.name;
                            assetSession.createSurface(path, std::move(surface), copy);
                            if (target.purpose == CreatePurpose::AssignMaterial && inspectedAsset)
                            {
                                const auto parts = previewCoordinator.assetPlayback(inspectedAsset).parts;
                                inspectedAsset->pendingAssignments[target.id] = {
                                    inspectedAsset->selectedAppearance().name,
                                    inspectedAsset->material,
                                    {parts.begin(), parts.end()}};
                            }
                            activeWorkspace       = ToolWorkspace::Assets;
                            editingEffect         = false;
                            listingRefreshSeconds = 0;
                            previewCoordinator.resetAssetPreview();
                            break;
                        }
                        if (target.type != ResourceType::Effect)
                        {
                            auto doc        = std::make_shared<CompositionDocument>();
                            doc->content.id = doc->definitionId = target.id;
                            doc->content.name                   = target.name;
                            doc->path                           = path;
                            doc->creating                       = true;
                            if (assets::AssetCatalog(GtsPaths::getProjectRoot() / "resources")
                                    .entries()
                                    .contains({assets::AssetKind::Prefab, target.id}))
                                throw std::runtime_error("Prefab ID already exists: " + target.id);
                            if (target.purpose == CreatePurpose::CopyPrefab)
                            {
                                if (!inspectedAsset || !inspectedAsset->composition)
                                    throw std::runtime_error("Open a definition first");
                                doc->content      = inspectedAsset->composition->content;
                                doc->content.id   = target.id;
                                doc->content.name = target.name;
                                doc->save(*markerCatalog);
                            }
                            if (command.boolValue)
                            {
                                if (!inspectedAsset || inspectedAsset->composition || !inspectedAsset->canPlace())
                                    throw std::runtime_error("Open and save a model before using From model");
                                auto& node        = doc->content.children.emplace_back();
                                node.name         = inspectedAsset->displayName;
                                node.local.scale  = inspectedAsset->manifest.scale;
                                auto& visual      = node.source.emplace<scene::Visual>();
                                visual.modelId    = inspectedAsset->manifest.id;
                                visual.appearance = inspectedAsset->selectedAppearance().name;
                            }
                            assetSession.openComposition(std::move(doc));
                            activeWorkspace       = ToolWorkspace::Assets;
                            editingEffect         = false;
                            listingRefreshSeconds = 0;
                            previewCoordinator.resetAssetPreview();
                            break;
                        }
                        if (particleSession.path() == path || std::ranges::any_of(inactiveEffects,
                                                                                  [&](const auto& item)
                                                                                  {
                                                                                      return item.second.path() == path;
                                                                                  }))
                            throw std::runtime_error("Effect already open at " + path.string());
                        next.create(path, target.name, target.id);
                        if (target.purpose == CreatePurpose::AttachEffect)
                        {
                            const auto doc =
                                inspectedAsset ? inspectedAsset->composition : worldEditor.currentDocument();
                            if (!doc)
                                throw std::runtime_error("Choose a parent composition");
                            doc->effectTargets[next.asset().id] = doc->selection;
                        }
                        state.status = "New effect. Save to publish.";
                    }
                    activeWorkspace = ToolWorkspace::Assets;
                    editingEffect   = true;
                    activateEffect(std::move(next));
                    listingRefreshSeconds = 0;
                    previewCoordinator.resetParticlePreview();
                }
                catch (const std::exception& failure)
                {
                    state.status = failure.what();
                    if (auto* active = assetSession.selected())
                        active->editStatus = state.status;
                }
                break;
            }
            case ToolCommandType::SaveParticleEffect:
                if (particleSession.save(state.status))
                {
                    listingRefreshSeconds = 0;
                    returnFromEffect(ctx, state, true);
                }
                break;

            case ToolCommandType::ReloadParticleEffect:
                if ((!command.boolValue || particleSession.save(state.status)) && particleSession.reload(state.status))
                    previewCoordinator.resetParticlePreview();
                break;

            case ToolCommandType::ToggleParticlePlayback:
                particleSession.togglePlayback(state.status);
                break;

            case ToolCommandType::RestartParticlePreview:
                previewCoordinator.resetParticlePreview();
                state.status = "PARTICLE PREVIEW RESTARTED";
                break;

            case ToolCommandType::AddEmitter:
            case ToolCommandType::DuplicateEmitter:
                if (particleSession.addEmitter(
                        command.value, command.type == ToolCommandType::DuplicateEmitter, state.status))
                    previewCoordinator.resetParticlePreview();
                break;

            case ToolCommandType::RenameEmitter:
                particleSession.renameEmitter(command.value, state.status);
                break;

            case ToolCommandType::RemoveEmitter:
                if (particleSession.removeEmitter(state.status))
                    previewCoordinator.resetParticlePreview();
                break;

            case ToolCommandType::SelectEmitter:
                particleSession.selectEmitter(command.index);
                break;

            case ToolCommandType::SelectModule:
                particleSession.selectModule(command.uintValue);
                break;

            case ToolCommandType::EditProperty:
                if (applyPropertyEdit(command, state.status))
                    previewCoordinator.resetParticlePreview();
                break;
            }
        }

        if (activeWorkspace == previous)
            return false;

        if (previous == ToolWorkspace::World)
            worldEditor.leaveWorld(ctx.world);
        listingRefreshSeconds = 0.0f;
        publishWorkspace(ctx, true);
        return true;
    }

    bool EngineToolShellSystem::applyPropertyEdit(const ToolCommand& command, std::string& status)
    {
        if (command.value == PropertyEmitterEnabled)
            return particleSession.setModuleParameter("emitterEnabled", command.boolValue, status, "spawn.basic");
        if (command.value == PropertyEmitterMaxParticles)
            return particleSession.setModuleParameter("maxParticles", command.uintValue, status, "spawn.basic");
        if (command.value == PropertyEmitterEmissionRate)
            return particleSession.setModuleParameter("emissionRate", command.floatValue, status, "spawn.basic");
        if (command.value == PropertyEmitterLifetimeMin)
            return particleSession.setModuleParameter("lifetimeMin", command.floatValue, status, "lifetime.basic");
        if (command.value == PropertyEmitterLifetimeMax)
            return particleSession.setModuleParameter("lifetimeMax", command.floatValue, status, "lifetime.basic");
        if (command.value == PropertyModuleEnabled)
            return particleSession.setSelectedModuleEnabled(command.boolValue, status);
        if (command.value.starts_with(PropertyModuleParameter))
            return particleSession.setModuleParameter(
                command.value.substr(PropertyModuleParameter.size()), command.floatValue, status);
        if (command.value == std::string(PropertyModuleEnum) + "textureId")
        {
            const auto& entries = assetSession.assets();
            if (!command.uintValue)
                return particleSession.setModuleParameter("textureId", std::string{}, status);
            const auto& image = entries.at(command.uintValue - 1).texture;
            return image && particleSession.setModuleParameter("textureId", image->id, status);
        }
        if (command.value == std::string(PropertyModuleEnum) + "modelId")
        {
            const auto& choices = assetSession.assets();
            if (command.uintValue >= choices.size() || choices[command.uintValue].manifest.id.empty())
                return false;
            return particleSession.setModuleParameter("modelId", choices[command.uintValue].manifest.id, status);
        }
        if (command.value.starts_with(PropertyModuleEnum))
            return particleSession.setModuleParameter(
                command.value.substr(PropertyModuleEnum.size()), command.uintValue, status);

        status = "UNKNOWN PROPERTY";
        return false;
    }
} // namespace gts::tools
