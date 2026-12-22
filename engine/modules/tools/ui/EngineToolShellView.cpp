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
    // Registry paths often include "./" while directory entries omit it.
    static void normalizeEffectPath(std::string& path)
    {
        if (path.starts_with("./"))
            path.erase(0, 2);
    }

    ToolShellView EngineToolShellSystem::buildView(const EcsControllerContext&         ctx,
                                                   const EngineToolStateComponent&     state,
                                                   const EngineToolWorkspaceComponent& workspace)
    {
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
        view.previewTexture        = previewCoordinator.particleTexture();
        view.assetPreviewTexture   = previewCoordinator.assetTexture();

        if (activeWorkspace == ToolWorkspace::World)
        {
            const auto& settings       = gts::debugdraw::ensureSettings(ctx.world);
            view.cameraGuidesAvailable = settings.enabled;
            view.cameraGuidesVisible   = settings.showCameras;
            if (ctx.registeredScenes)
            {
                view.scenes.reserve(ctx.registeredScenes->size());
                for (const RegisteredSceneInfo& scene : *ctx.registeredScenes)
                {
                    const auto& label = scene.displayName.empty() ? scene.id : scene.displayName;
                    view.scenes.push_back({scene.id, label, scene.id == view.activeSceneName});
                }
            }
            return view;
        }

        if (activeWorkspace == ToolWorkspace::Assets)
        {
            assetSession.refresh({GtsPaths::getProjectRoot() / "resources/assets",
                                  "resources/assets",
                                  "../resources/assets",
                                  "../../resources/assets"});
            const size_t count = assetSession.assets().size();
            if (assetOffset >= count)
                assetOffset = count == 0 ? 0 : (count - 1) / AssetPageSize * AssetPageSize;
            view.assetOffset = assetOffset;
            fillAssetRows(view);
            fillSelectedAsset(view);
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
        }
        else
        {
            collectEffectPaths(ctx.world);
            particleSession.clampSelection();
            fillParticleRows(view);
            fillPreviewSummary(ctx, view);
        }

        fillPropertySections(view);
        return view;
    }

    void EngineToolShellSystem::fillAssetRows(ToolShellView& view) const
    {
        const std::vector<AssetBrowserEntry>& assets = assetSession.assets();
        view.assetTotal                              = assets.size();
        const size_t end                             = std::min(assets.size(), assetOffset + AssetPageSize);
        for (size_t i = assetOffset; i < end; ++i)
        {
            const AssetBrowserEntry& asset = assets[i];
            ToolSelectableRowData    row;
            row.id        = asset.manifestPath;
            row.selected  = i == assetSession.selectedIndex();
            row.warning   = !asset.valid;
            row.primary   = toolui::compact(assetDisplayName(asset), 30);
            row.secondary = asset.valid ? assetMaterialModeSummary(asset.manifest.materialMode) : "invalid";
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
        view.particleLoaded   = particleSession.hasAsset();
        view.particleDirty    = particleSession.isDirty();
        view.particlePlaying  = particleSession.isPlaying();
        view.particlePath     = particleSession.path();
        view.particleTitle    = particleSession.title();
        view.previewTimeScale = particleSession.timeScale();

        normalizeEffectPath(view.particlePath);
        view.effects.reserve(effectPaths.size());
        for (const auto& path : effectPaths)
        {
            std::filesystem::path label(path);
            label.replace_extension();
            if (path.starts_with("resources/particles/"))
                label = label.lexically_relative("resources/particles");
            view.effects.push_back({path, label.generic_string(), path == view.particlePath});
        }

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
            else if (!emitter.descriptor.enabled)
                row.secondary = "Disabled";
            else
            {
                view.previewMaxParticles += emitter.descriptor.maxParticles;
                view.previewLooping = view.previewLooping || emitter.descriptor.looping;
            }
            row.warning = !row.secondary.empty();
            view.emitters.push_back(std::move(row));
        }

        const ParticleEffectEmitter* emitter = particleSession.selectedEmitter();
        if (!emitter)
            return;
        for (const auto& module : emitter->modules)
        {
            ToolSelectableRowData row;
            row.id       = module.typeId;
            row.primary  = module.displayName;
            row.selected = view.modules.size() == particleSession.selectedModuleIndex();
            row.warning  = !module.enabled;
            if (!module.enabled)
                row.secondary = "Disabled";
            view.modules.push_back(std::move(row));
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

        for (auto& path : effectPaths)
            normalizeEffectPath(path);
        std::sort(effectPaths.begin(),
                  effectPaths.end(),
                  [](const auto& left, const auto& right)
                  {
                      const bool local = left.starts_with("resources/");
                      return local == right.starts_with("resources/") ? left < right : local;
                  });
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
} // namespace gts::tools
