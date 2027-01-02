#include "GtsJsonParser.h"
#include "EngineToolShellSystem.h"
#include "RendererParticleSceneFeature.h"
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "AssetBrowserSession.h"
#include "ColliderComponent.h"
#include "ColliderInspector.h"
#include "ColliderShape.h"
#include "DebugDrawSettingsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolInputCaptureSystem.h"
#include "EngineToolPreviewCoordinator.h"
#include "EngineToolShellComposition.h"
#include "EngineToolStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "GraphicsConstants.h"
#include "InputBindingRegistry.h"
#include "ParticleEditorSession.h"
#include "ParticleEffectAsset.h"
#include "ParticleEmitterComponent.h"
#include "ParticleModuleAuthoring.h"
#include "RegisteredSceneInfo.h"
#include "ToolLaunchPreset.h"
#include "ToolCommand.h"
#include "ToolStringUtils.h"
#include "UiSystem.h"

namespace gts::tools
{
    // Registry paths often include "./" while directory entries omit it.
    static std::string effectPath(const std::filesystem::path& path)
    {
        std::error_code error;
        const auto      target = std::filesystem::weakly_canonical(path, error);
        return (error ? path.lexically_normal() : target).generic_string();
    }

    void EngineToolShellSystem::fillView(const EcsControllerContext&     ctx,
                                         const EngineToolStateComponent& state,
                                         ToolShellView&                  view) const
    {
        const auto& workspace      = ctx.world.getSingleton<EngineToolWorkspaceComponent>();
        view.activeWorkspace       = activeWorkspace;
        view.topBarHeight          = workspace.topBarHeight;
        view.viewportToolbarHeight = workspace.viewportToolbarHeight;
        view.leftPaneWidth         = workspace.leftRailWidth;
        view.rightPaneWidth        = workspace.rightPaneWidth;
        view.bottomDockHeight      = workspace.bottomDockHeight;
        view.bottomBarHeight       = workspace.bottomBarHeight;
        view.viewportX             = workspace.viewportX;
        view.viewportY             = workspace.viewportY;
        view.viewportWidth         = workspace.viewportWidth;
        view.viewportHeight        = workspace.viewportHeight;
        view.activeSceneName       = ctx.activeSceneName == nullptr ? "" : *ctx.activeSceneName;
        if (!view.isolated)
            view.status = state.status;
        if (activeWorkspace == ToolWorkspace::Dialogue)
            return;
        view.previewTexture = previewCoordinator.texture();
        if (activeWorkspace != ToolWorkspace::World)
        {
            for (const auto& [key, doc] : assetSession.openDocuments())
                view.documents.push_back(
                    {key,
                     doc.displayName,
                     activeWorkspace == ToolWorkspace::Assets && !view.editingEffect && &doc == assetSession.selected(),
                     "",
                     doc.dirty()});
            if (particleSession.hasAsset())
            {
                const auto add = [&](const ParticleEditorSession& effect)
                {
                    view.documents.push_back({"particle:" + effect.asset().id,
                                              effect.title(),
                                              view.editingEffect && &effect == &particleSession,
                                              "particle",
                                              effect.isDirty()});
                };
                for (const auto& [path, effect] : inactiveEffects)
                    add(effect);
                add(particleSession);
            }
            else
                for (const auto& [path, effect] : inactiveEffects)
                    view.documents.push_back({path, effect.title(), false, "particle", effect.isDirty()});
            std::ranges::sort(view.documents, {}, &ToolSelectableRowData::id);
        }

        if (activeWorkspace == ToolWorkspace::World)
        {
            if (ctx.registeredScenes)
            {
                view.scenes.reserve(ctx.registeredScenes->size());
                for (const RegisteredSceneInfo& scene : *ctx.registeredScenes)
                {
                    const auto& label = scene.displayName.empty() ? scene.id : scene.displayName;
                    view.scenes.push_back({scene.id, label, scene.id == view.activeSceneName});
                }
            }
        }
        view.docks       = workspace.docks;
        view.maximized   = workspace.bottomDockHeight == 0;
        view.projectOpen = dockSettings.projectOpen;
        fillAssetRows(view);
        if (view.editingEffect)
        {
            fillParticleRows(view);
            if (!view.particleLoaded)
                view.previewMessage = "Choose an effect to preview";
            fillPreviewSummary(ctx, view);
        }

        if (view.isolated)
            return;
        if (activeWorkspace != ToolWorkspace::World)
            fillPropertySections(view);

        const auto* asset =
            activeWorkspace == ToolWorkspace::Assets && !view.editingEffect ? assetSession.selected() : nullptr;
        const bool canInspect = asset ? asset->valid && !asset->prefab && !asset->texture && !asset->surface
                                      : view.canInspect && view.colliderSource != ColliderSource::ReadOnly;
        if (!view.debugGuidesAvailable || (!view.colliderFilter.solids && !view.colliderFilter.triggers) || !canInspect)
            return;

        if (!asset && state.selection.size() > 1)
            return;
        std::span<const physics::ColliderShape> shapes;
        if (asset)
        {
            shapes              = asset->colliders();
            view.collisionNode  = asset->manifest.collisionNode;
            view.colliderSource = asset->editable ? ColliderSource::Asset : ColliderSource::ReadOnly;
        }
        else if (ctx.world.hasComponent<ColliderComponent>(state.selectedEntity))
            shapes = ctx.world.getComponent<ColliderComponent>(state.selectedEntity).shapes;

        const auto& highlight = ctx.world.getSingleton<debugdraw::DebugDrawSettingsComponent>().colliderHighlight;

        ToolCommand select(ToolCommandType::HighlightCollider, activeWorkspace);
        if (asset)
            select.value = asset->manifestPath;
        else
            select.index = state.selectedEntity.id;
        view.propertySections.insert(view.propertySections.begin(),
                                     ColliderInspector::describe(shapes,
                                                                 highlight.shape,
                                                                 std::move(select),
                                                                 view.colliderSource,
                                                                 view.collisionNode,
                                                                 view.colliderFilter));
    }

    void EngineToolShellSystem::fillAssetRows(ToolShellView& view) const
    {
        const std::vector<ProjectAsset>& assets = assetSession.assets();
        const auto*                      asset  = assetSession.selected();
        view.assetSearch                        = assetSession.filter();
        view.assets.reserve(assets.size());
        const bool canPlace  = view.isolated || view.activeWorkspace == ToolWorkspace::World;
        const bool canAssign = asset && asset->editable && !asset->texture && !asset->surface && !asset->prefab &&
                               view.activeWorkspace == ToolWorkspace::Assets && !view.editingEffect && !view.isolated;
        for (const auto& entry : assets)
        {
            if (!entry.matches)
                continue;
            auto& row  = view.assets.emplace_back();
            row.id     = entry.key();
            row.folder = (entry.texture || entry.prefab || entry.surface
                              ? std::filesystem::path(entry.resourcePath).parent_path()
                              : std::filesystem::path("assets") /
                                    std::filesystem::path(entry.resourcePath).parent_path().parent_path())
                             .generic_string();
            const bool canDropTexture =
                view.activeWorkspace == ToolWorkspace::Assets && (view.editingEffect || (asset && asset->surface));
            if (entry.valid && entry.error.empty() &&
                (entry.texture   ? canDropTexture
                 : entry.surface ? canAssign
                                 : canPlace))
                row.dragKey = row.id;
            row.usage   = entry.users.empty() ? "No authored users"
                                              : std::to_string(entry.users.size()) + " users / " + entry.users.front();
            row.warning = !entry.valid || !entry.error.empty();
            row.primary = entry.displayName;
            row.secondary = entry.texture ? "Texture" : entry.surface ? "Material" : entry.prefab ? "Prefab" : "Model";
            row.thumbnail = entry.thumbnail;
            row.thumbnailSpace = entry.thumbnailSpace;
            if (!entry.valid)
                row.secondary = "Invalid";
        }
        if (canPlace && toolui::matchesSearch("light:Point Light", view.assetSearch))
        {
            auto& row     = view.assets.emplace_back();
            row.id        = "light:point";
            row.primary   = "Point Light";
            row.secondary = "Light";
            row.kind      = ObjectKind::Light;
            row.dragKey   = row.id;
        }
        if (canPlace)
            for (const auto& type : markerCatalog->types)
            {
                if (type.gridPlane || !toolui::matchesSearch("marker:" + type.label, view.assetSearch))
                    continue;
                auto& row     = view.assets.emplace_back();
                row.id        = "marker:" + type.id;
                row.folder    = "Markers";
                row.primary   = type.label;
                row.dragKey   = row.id;
                row.secondary = "Marker";
            }
        for (const auto& effect : effectRows)
        {
            if (!toolui::matchesSearch("particle:" + effect.primary + " " + effect.folder + " " + effect.id,
                                       view.assetSearch))
                continue;
            auto& row = view.assets.emplace_back(effect);
            if (canPlace && assetSession.files().contains(row.id))
                row.dragKey = row.id;
        }
        if (view.activeWorkspace == ToolWorkspace::World || view.editingEffect)
            return;
        view.textureSelected = asset && asset->texture;
        if (view.textureSelected)
        {
            view.texturePreview      = asset->thumbnail;
            view.texturePreviewSpace = asset->thumbnailSpace;
            if (view.texturePreview.empty())
                view.previewMessage = "Rebuild to stage this texture";
        }
        view.surfaceSelected = asset && asset->surface;
        view.prefabSelected  = asset && asset->prefab;
        view.assetTitle      = asset ? asset->displayName : "None";
        if (view.isolated)
        {
            view.assetTitle = asset->composition->content.name;
            view.canPlace   = asset->canPlace();
            if (!asset->editStatus.empty())
                view.status = asset->editStatus;
            if (!asset->error.empty())
                view.status = asset->error;
            if (asset->sourceMissing)
                view.status = "Definition missing. Save as a copy or close the tab";
            view.assetMissing   = asset->sourceMissing;
            view.previewMessage = previewCoordinator.assetError(asset->manifestPath);
            return;
        }
        if (!asset)
            view.previewMessage = "Double-click an asset or use + to create one";
        else if (!asset->valid)
            view.previewMessage = asset->error;
        else if (!asset->texture)
            view.previewMessage = previewCoordinator.assetError(asset->manifestPath);
        view.status = asset ? asset->manifestPath : "";
        if (!asset || !asset->valid)
            return;

        view.documentDirty = asset->dirty();
        view.canUndo       = asset->history.pending(false) != nullptr;
        view.canRedo       = asset->history.pending(true) != nullptr;
        view.assetMissing  = asset->sourceMissing;
        view.canPlace      = asset->canPlace() && view.previewMessage.empty();
        if (view.documentDirty)
            view.assetTitle += " *";
        if (asset->sourceMissing)
            view.status = "Source missing. Restore the project manifest or discard the draft.";
        else if (!asset->error.empty())
            view.status = asset->error;
        else if (!asset->editStatus.empty())
            view.status = asset->editStatus;
        else if (view.colliderFilter.solids && !asset->editable && !asset->prefab)
            view.status = "Read-only preview. Edit the project asset manifest.";
    }

    void EngineToolShellSystem::fillParticleRows(ToolShellView& view) const
    {
        view.particleEditable = particleSession.editable();
        view.particleLoaded   = particleSession.hasAsset();
        view.particleDirty    = particleSession.isDirty();
        view.particlePlaying  = particleSession.isPlaying();
        view.particlePath     = particleSession.path();
        view.particleTitle    = particleSession.title();
        view.previewTimeScale = particleSession.timeScale();

        if (!view.particleLoaded)
            return;

        for (const auto& emitter : particleSession.asset().emitters)
        {
            ToolSelectableRowData row;
            row.id       = emitter.stableId;
            row.primary  = emitter.name;
            row.selected = view.emitters.size() == particleSession.selectedEmitterIndex();
            if (!emitter.compiledProgram.valid)
                row.secondary = "Invalid";
            else if (!emitter.compiledProgram.runtimeDescriptor.enabled)
                row.secondary = "Disabled";
            else
            {
                view.previewMaxParticles += emitter.compiledProgram.runtimeDescriptor.maxParticles;
                view.previewLooping = view.previewLooping || emitter.compiledProgram.runtimeDescriptor.looping;
            }
            row.warning = !row.secondary.empty();
            view.emitters.push_back(std::move(row));
        }
    }

    void EngineToolShellSystem::fillPreviewSummary(const EcsControllerContext& ctx, ToolShellView& view) const
    {
        if (!particleSession.hasAsset())
            return;

        if (!ctx.world.hasAny<EditorPreviewRenderComponent>())
            return;

        const ParticleFrameData& particleData =
            ctx.world.getSingleton<EditorPreviewRenderComponent>().data.particleData;
        view.previewRenderedParticles = particleData.renderedParticleCount;
        if (view.previewRenderedParticles == 0)
        {
            view.previewRenderedParticles =
                static_cast<uint32_t>(particleData.instances.size() + particleData.meshInstances.size());
        }
    }

    std::string EngineToolShellSystem::assetMaterialModeSummary(assets::AssetMaterialMode mode)
    {
        switch (mode)
        {
        case assets::AssetMaterialMode::CookedMeshMaterials:
            return "lit cooked materials";
        case assets::AssetMaterialMode::UnlitMeshMaterials:
            return "unlit mesh materials";
        case assets::AssetMaterialMode::UnlitTextureOverride:
        default:
            return "unlit texture override";
        }
    }

    std::string EngineToolShellSystem::vec3Text(const glm::vec3& value)
    {
        return toolui::fixed(value.x, 2) + ", " + toolui::fixed(value.y, 2) + ", " + toolui::fixed(value.z, 2);
    }

    std::string EngineToolShellSystem::boundsText(const assets::AssetManifestBounds& bounds)
    {
        return "min " + vec3Text(bounds.min) + "\nmax " + vec3Text(bounds.max);
    }

    void EngineToolShellSystem::refreshEffectRows(ECSWorld& world)
    {
        effectRows.clear();
        runtimeEffectPaths.clear();
        const auto index = assetSession.projectIndex();
        for (const auto& [key, file] : assetSession.files())
        {
            const auto& location = index->catalog->resolve({assets::AssetKind::Particle, key.substr(9)});
            if (particleSession.hasAsset() && key == "particle:" + particleSession.asset().id)
                particleSession.followProjectFile(file);
            else if (auto tab = inactiveEffects.find(key); tab != inactiveEffects.end())
                tab->second.followProjectFile(file);
            auto& row     = effectRows.emplace_back();
            row.id        = key;
            row.kind      = ObjectKind::Effect;
            row.primary   = location.displayName;
            row.folder    = file.parent_path().lexically_relative(index->catalog->resources()).generic_string();
            row.secondary = "Effect";
        }
        std::vector<std::string> effectPaths;
        runtimeEffects.refresh({"resources/particles"});
        for (const auto& file : runtimeEffects.files())
            effectPaths.push_back(file.generic_string());

        gts::rendering::appendParticleEffectPaths(world, effectPaths);

        world.forEach<ParticleEmitterComponent>(
            [&](Entity, ParticleEmitterComponent& emitter)
            {
                if (!emitter.effectPath.empty())
                    effectPaths.push_back(emitter.effectPath);
            });

        for (auto& path : effectPaths)
            path = effectPath(path);
        std::ranges::sort(effectPaths);
        effectPaths.erase(std::unique(effectPaths.begin(), effectPaths.end()), effectPaths.end());
        for (const auto& path : effectPaths)
        {
            try
            {
                const auto json = GtsJsonParser::loadFile(path);
                const auto key  = "particle:" + json.requireNonBlankString("id");
                if (assetSession.files().contains(key) || !runtimeEffectPaths.emplace(key, path).second)
                    continue;
                auto& row     = effectRows.emplace_back();
                row.id        = key;
                row.primary   = json.requireObject("metadata").requireNonBlankString("name");
                row.kind      = ObjectKind::Effect;
                row.secondary = "Runtime FX";
                row.folder    = "Runtime";
            }
            catch (const std::exception& error)
            {
                auto& row   = effectRows.emplace_back();
                row.id      = path;
                row.primary = std::filesystem::path(path).stem().string();
                row.warning = true;
                row.usage   = error.what();
                row.kind    = ObjectKind::Effect;
                row.folder  = "Runtime";
            }
        }
        std::ranges::sort(effectRows, {}, &ToolSelectableRowData::primary);
    }
} // namespace gts::tools
