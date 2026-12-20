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
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EditorPreviewRenderData.h"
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
#include "UiSystem.h"

namespace gts::tools
{
    ToolShellView EngineToolShellSystem::buildView(const EcsControllerContext&         ctx,
                                                   EngineToolStateComponent&           state,
                                                   const EngineToolWorkspaceComponent& workspace)
    {
        collectEffectPaths(ctx.world);
        assetSession.refresh({GtsPaths::getProjectRoot() / "resources/assets",
                              "resources/assets",
                              "../resources/assets",
                              "../../resources/assets"});
        clampPaging(ctx);
        particleSession.clampSelection();

        ToolShellView view;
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
        view.status                = state.status;
        view.sceneOffset           = sceneOffset;
        view.effectOffset          = effectOffset;
        view.assetOffset           = assetOffset;
        view.previewTexture        = previewCoordinator.particleTexture();
        view.assetPreviewTexture   = previewCoordinator.assetTexture();
        view.particleLoaded        = particleSession.hasAsset();
        view.particleDirty         = particleSession.isDirty();
        view.particlePlaying       = particleSession.isPlaying();
        view.particlePath          = particleSession.path();
        view.particleTitle         = particleSession.title();
        view.previewTimeScale      = particleSession.timeScale();

        if (const ParticleEffectEmitter* emitter = particleSession.selectedEmitter())
        {
            view.hasSelectedEmitter     = true;
            view.selectedEmitterEnabled = emitter->descriptor.enabled;
            view.previewEmitterName     = emitter->name.empty() ? emitter->stableId : emitter->name;
            if (const auto* module = particleSession.selectedModule())
            {
                view.hasSelectedModule     = true;
                view.selectedModuleEnabled = module->enabled;
                view.previewModuleName     = module->displayName.empty() ? module->typeId : module->displayName;
            }
        }

        fillSceneRows(ctx, view);
        fillEffectRows(view);
        fillAssetRows(view);
        fillSelectedAsset(view);
        fillParticleRows(view);
        fillPreviewSummary(ctx, view);
        fillPropertySections(view);
        fillDiagnostics(view);
        return view;
    }

    void EngineToolShellSystem::fillSceneRows(const EcsControllerContext& ctx, ToolShellView& view)
    {
        const std::vector<RegisteredSceneInfo>* scenes = ctx.registeredScenes;
        const std::string activeScene                  = ctx.activeSceneName == nullptr ? "" : *ctx.activeSceneName;
        view.sceneTotal                                = scenes == nullptr ? 0 : scenes->size();
        if (scenes == nullptr)
            return;

        const size_t end = std::min(scenes->size(), sceneOffset + ScenePageSize);
        for (size_t i = sceneOffset; i < end; ++i)
        {
            const RegisteredSceneInfo& scene   = (*scenes)[i];
            const std::string          display = scene.displayName.empty() ? scene.id : scene.displayName;
            ToolSceneRow               row;
            row.id     = scene.id;
            row.active = scene.id == activeScene;
            row.label  = toolui::compact(display, 30);
            view.scenes.push_back(std::move(row));
        }
    }

    void EngineToolShellSystem::fillEffectRows(ToolShellView& view)
    {
        view.effectTotal = effectPaths.size();
        const size_t end = std::min(effectPaths.size(), effectOffset + EffectPageSize);
        for (size_t i = effectOffset; i < end; ++i)
        {
            ToolEffectRow row;
            row.path   = effectPaths[i];
            row.active = row.path == particleSession.path();
            row.label  = toolui::compact(toolui::stemName(row.path), 30);
            view.effects.push_back(std::move(row));
        }
    }

    void EngineToolShellSystem::fillAssetRows(ToolShellView& view) const
    {
        const std::vector<AssetBrowserEntry>& assets = assetSession.assets();
        view.assetTotal                              = assets.size();
        const size_t end                             = std::min(assets.size(), assetOffset + AssetPageSize);
        for (size_t i = assetOffset; i < end; ++i)
        {
            const AssetBrowserEntry& asset = assets[i];
            ToolAssetRow             row;
            row.manifestPath = asset.manifestPath;
            row.active       = i == assetSession.selectedIndex();
            row.valid        = asset.valid;
            row.label        = toolui::compact(assetDisplayName(asset), 30);
            row.summary      = asset.valid ? assetMaterialModeSummary(asset.manifest.materialMode) : "invalid";
            view.assets.push_back(std::move(row));
        }
    }

    void EngineToolShellSystem::fillSelectedAsset(ToolShellView& view) const
    {
        const AssetBrowserEntry* asset = assetSession.selected();
        if (asset == nullptr)
            return;

        view.assetSelected      = true;
        view.assetSelectedValid = asset->valid;
        view.assetManifestPath  = asset->manifestPath;
        if (!asset->valid)
        {
            view.assetTitle = toolui::stemName(std::filesystem::path(asset->manifestPath).parent_path().string());
            view.assetError = asset->error;
            return;
        }

        view.assetTitle        = assetDisplayName(*asset);
        view.assetModelPath    = asset->manifest.modelPath;
        view.assetTexturePath  = asset->manifest.fallbackTexturePath;
        view.assetSourcePath   = asset->manifest.sourceModelPath;
        view.assetMaterialMode = assetMaterialModeSummary(asset->manifest.materialMode);
        view.assetBounds       = boundsText(asset->manifest.bounds);
    }

    void EngineToolShellSystem::fillParticleRows(ToolShellView& view) const
    {
        if (!particleSession.hasAsset())
            return;

        const ParticleEffectAsset& asset      = particleSession.asset();
        const size_t               emitterEnd = std::min(asset.emitters.size(), EmitterPageSize);
        for (size_t i = 0; i < emitterEnd; ++i)
        {
            const ParticleEffectEmitter& emitter = asset.emitters[i];
            ToolEmitterRow               row;
            row.index   = i;
            row.active  = i == particleSession.selectedEmitterIndex();
            row.enabled = emitter.descriptor.enabled;
            row.label   = toolui::compact(emitter.name.empty() ? emitter.stableId : emitter.name, 22);
            row.summary = emitter.descriptor.enabled ? "on" : "off";
            if (!emitter.compiledProgram.valid)
                row.summary += " invalid";
            else
                row.summary += " " + std::to_string(emitter.compiledProgram.modules.size()) + " modules";
            view.emitters.push_back(std::move(row));
        }

        const ParticleEffectEmitter* emitter = particleSession.selectedEmitter();
        if (emitter == nullptr)
            return;

        const size_t moduleEnd = std::min(emitter->modules.size(), ModulePageSize);
        for (size_t i = 0; i < moduleEnd; ++i)
        {
            const gts::particles::ParticleModuleInstance&   module = emitter->modules[i];
            const gts::particles::ParticleModuleDefinition* definition =
                gts::particles::findParticleModuleDefinition(module.typeId);

            ToolModuleRow row;
            row.index   = i;
            row.active  = i == particleSession.selectedModuleIndex();
            row.enabled = module.enabled;
            row.label   = toolui::compact(module.displayName.empty() ? module.typeId : module.displayName, 22);
            row.summary = definition == nullptr
                              ? std::string("custom")
                              : std::string(gts::particles::executionStageShortLabel(definition->executionStage));
            row.summary += " " + std::to_string(module.parameters.size()) + " params";
            view.modules.push_back(std::move(row));
        }
    }

    void EngineToolShellSystem::fillPreviewSummary(const EcsControllerContext& ctx, ToolShellView& view) const
    {
        if (!particleSession.hasAsset())
            return;

        const ParticleEffectAsset& asset = particleSession.asset();
        view.previewEmitterCount         = static_cast<uint32_t>(asset.emitters.size());
        for (const ParticleEffectEmitter& emitter : asset.emitters)
        {
            if (emitter.descriptor.enabled)
            {
                view.previewMaxParticles += emitter.descriptor.maxParticles;
                view.previewLooping = view.previewLooping || emitter.descriptor.looping;
            }
        }

        if (const ParticleEffectEmitter* emitter = particleSession.selectedEmitter())
            view.previewModuleCount = static_cast<uint32_t>(emitter->modules.size());

        if (!ctx.world.hasAny<EditorPreviewRenderComponent>())
            return;

        const ParticleFrameData& particleData =
            ctx.world.getSingleton<EditorPreviewRenderComponent>().data.particleData;
        view.previewLiveParticles     = particleData.simulatedParticleCount;
        view.previewRenderedParticles = particleData.renderedParticleCount;
        if (view.previewRenderedParticles == 0)
        {
            view.previewRenderedParticles =
                static_cast<uint32_t>(particleData.instances.size() + particleData.meshInstances.size());
        }
    }

    void EngineToolShellSystem::fillDiagnostics(ToolShellView& view) const
    {
        if (activeWorkspace == ToolWorkspace::World)
        {
            view.diagnostics.push_back("Viewport: runtime scene");
            view.diagnostics.push_back("Input: UI panes capture; viewport passes through");
            view.diagnostics.push_back("Mode: Runtime");
            return;
        }

        if (activeWorkspace == ToolWorkspace::Assets)
        {
            view.diagnostics.push_back("Assets: " + std::to_string(assetSession.assets().size()) + " manifests");
            if (const AssetBrowserEntry* asset = assetSession.selected())
            {
                view.diagnostics.push_back(std::string("Selected: ") + assetDisplayName(*asset));
                view.diagnostics.push_back(std::string("Manifest: ") + (asset->valid ? "valid" : "invalid"));
                if (!asset->valid)
                    view.diagnostics.push_back(toolui::compact(asset->error, 52));
            }
            else
            {
                view.diagnostics.push_back("Selected: none");
            }
            return;
        }

        view.diagnostics.push_back(std::string("Preview: ") + (particleSession.isPlaying() ? "playing" : "paused"));
        view.diagnostics.push_back(std::string("Asset: ") + (particleSession.isDirty() ? "dirty" : "saved"));

        const ParticleEffectEmitter* emitter = particleSession.selectedEmitter();
        if (emitter == nullptr)
        {
            view.diagnostics.push_back("Emitter: none");
            return;
        }

        view.diagnostics.push_back(std::string("Emitter program: ") +
                                   (emitter->compiledProgram.valid ? "valid" : "invalid"));
        view.diagnostics.push_back("Compiled modules: " + std::to_string(emitter->compiledProgram.modules.size()));
    }

    std::string EngineToolShellSystem::assetDisplayName(const AssetBrowserEntry& asset)
    {
        if (asset.valid && !asset.manifest.displayName.empty())
            return asset.manifest.displayName;

        const std::filesystem::path manifestPath(asset.manifestPath);
        const std::string           folder = manifestPath.parent_path().filename().string();
        return folder.empty() ? toolui::fileName(asset.manifestPath) : folder;
    }

    std::string EngineToolShellSystem::assetMaterialModeSummary(AssetMaterialMode mode)
    {
        switch (mode)
        {
        case AssetMaterialMode::CookedMeshMaterials:
            return "lit cooked materials";
        case AssetMaterialMode::UnlitTextureOverride:
        default:
            return "unlit texture override";
        }
    }

    std::string EngineToolShellSystem::vec3Text(const glm::vec3& value)
    {
        return toolui::fixed(value.x, 2) + ", " + toolui::fixed(value.y, 2) + ", " + toolui::fixed(value.z, 2);
    }

    std::string EngineToolShellSystem::boundsText(const AssetManifestBounds& bounds)
    {
        return "min " + vec3Text(bounds.min) + "  max " + vec3Text(bounds.max);
    }

    void EngineToolShellSystem::collectEffectPaths(ECSWorld& world)
    {
        effectPaths.clear();

        if (world.hasAny<ParticleEffectRegistryComponent>())
        {
            const ParticleEffectRegistryComponent& registry = world.getSingleton<ParticleEffectRegistryComponent>();
            for (const auto& entry : registry.effects)
                effectPaths.push_back(entry.first);
        }

        world.forEach<ParticleEmitterComponent>(
            [&](Entity, ParticleEmitterComponent& emitter)
            {
                if (!emitter.effectPath.empty())
                    effectPaths.push_back(emitter.effectPath);
            });

        scanParticleEffectDirectory("resources/particles");
        scanParticleEffectDirectory("../resources/particles");
        scanParticleEffectDirectory("../../resources/particles");

        if (!particleSession.path().empty())
            effectPaths.push_back(particleSession.path());

        std::sort(effectPaths.begin(), effectPaths.end());
        effectPaths.erase(std::unique(effectPaths.begin(), effectPaths.end()), effectPaths.end());
    }

    void EngineToolShellSystem::scanParticleEffectDirectory(const std::filesystem::path& rootPath)
    {
        std::error_code ec;
        if (!std::filesystem::exists(rootPath, ec) || !std::filesystem::is_directory(rootPath, ec))
            return;

        const std::filesystem::recursive_directory_iterator end;
        std::filesystem::recursive_directory_iterator       it(
            rootPath, std::filesystem::directory_options::skip_permission_denied, ec);
        while (!ec && it != end)
        {
            const std::filesystem::directory_entry& entry = *it;
            if (entry.is_regular_file(ec) && entry.path().extension() == ".json")
                effectPaths.push_back(entry.path().generic_string());
            it.increment(ec);
        }
    }

    void EngineToolShellSystem::clampPaging(const EcsControllerContext& ctx)
    {
        const size_t sceneTotal = ctx.registeredScenes == nullptr ? 0 : ctx.registeredScenes->size();
        if (sceneTotal == 0)
            sceneOffset = 0;
        else if (sceneOffset >= sceneTotal)
            sceneOffset = ((sceneTotal - 1) / ScenePageSize) * ScenePageSize;

        if (effectPaths.empty())
            effectOffset = 0;
        else if (effectOffset >= effectPaths.size())
            effectOffset = ((effectPaths.size() - 1) / EffectPageSize) * EffectPageSize;

        const size_t assetTotal = assetSession.assets().size();
        if (assetTotal == 0)
            assetOffset = 0;
        else if (assetOffset >= assetTotal)
            assetOffset = ((assetTotal - 1) / AssetPageSize) * AssetPageSize;
    }
} // namespace gts::tools
