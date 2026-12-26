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
#include <span>
#include <string>
#include <variant>
#include <utility>
#include <vector>
#include "AssetBrowserSession.h"
#include "ColliderComponent.h"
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
#include "ToolPropertyTypes.h"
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
        view.previewTexture        = previewCoordinator.texture();

        auto& settings             = debugdraw::ensureSettings(ctx.world);
        view.debugGuidesAvailable  = settings.enabled && activeWorkspace != ToolWorkspace::Particles;
        view.cameraGuidesVisible   = settings.showCameras;
        view.colliderGuidesVisible = settings.showColliders;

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
            worldEditor.fillView(ctx, state, view);
        }
        else if (activeWorkspace == ToolWorkspace::Assets)
            fillAssetRows(view);
        else
        {
            particleSession.clampSelection();
            fillParticleRows(view);
            if (!view.particleLoaded)
                view.previewMessage = "Choose an effect to preview";
            fillPreviewSummary(ctx, view);
        }

        if (activeWorkspace != ToolWorkspace::World)
            fillPropertySections(view);

        const auto* asset      = activeWorkspace == ToolWorkspace::Assets ? assetSession.selected() : nullptr;
        const bool  canInspect = view.details || (asset && asset->valid);
        if (!view.debugGuidesAvailable || !view.colliderGuidesVisible || !canInspect)
        {
            settings.colliderHighlight = {};
            return view;
        }

        std::span<const physics::ColliderShape> shapes;
        if (asset)
            shapes = asset->manifest.colliders;
        else if (ctx.world.hasComponent<ColliderComponent>(state.selectedEntity))
            shapes = ctx.world.getComponent<ColliderComponent>(state.selectedEntity).shapes;

        auto&      highlight = settings.colliderHighlight;
        const bool sameOwner =
            asset ? highlight.manifest == asset->manifestPath : highlight.entity == state.selectedEntity;
        if (highlight.shape != 0 && (!sameOwner || highlight.shape > shapes.size()))
            highlight = {};

        ToolPropertySection section;
        section.title       = "Colliders";
        section.collapseKey = "colliders";
        section.labelWidth  = asset ? 0.21f : 0.30f;
        if (shapes.empty())
            section.properties.push_back(readOnlyProperty("collider.shapes", "Shapes", "None"));
        else
        {
            auto& selector             = section.properties.emplace_back();
            selector.id                = "collider.shape";
            selector.displayName       = "Shape";
            selector.kind              = ToolPropertyKind::Enum;
            selector.uintValue         = highlight.shape;
            selector.command.type      = ToolCommandType::HighlightCollider;
            selector.command.workspace = activeWorkspace;
            if (asset)
                selector.command.value = asset->manifestPath;
            else
                selector.command.index = state.selectedEntity.id;

            selector.enumValues.push_back({0, "All shapes"});
            for (const auto& shape : shapes)
            {
                const auto  number = static_cast<uint32_t>(selector.enumValues.size());
                const char* type   = "Capsule";
                if (std::holds_alternative<physics::Box>(shape.geometry))
                    type = "Box";
                else if (std::holds_alternative<physics::Sphere>(shape.geometry))
                    type = "Sphere";
                const auto role = shape.role == physics::ColliderRole::Trigger ? "Trigger" : "Solid";
                selector.enumValues.push_back({number, std::to_string(number) + "  " + type + " / " + role});
            }
        }
        view.propertySections.insert(view.propertySections.begin(), std::move(section));
        return view;
    }

    void EngineToolShellSystem::fillAssetRows(ToolShellView& view) const
    {
        const std::vector<AssetBrowserEntry>& assets = assetSession.assets();
        const auto*                           asset  = assetSession.selected();
        view.assetSearch                             = assetSession.filter();
        view.assets.reserve(assets.size());
        for (const auto& entry : assets)
        {
            if (!entry.matches)
                continue;
            auto& row    = view.assets.emplace_back();
            row.id       = entry.manifestPath;
            row.selected = &entry == asset;
            row.warning  = !entry.valid;
            row.primary  = entry.displayName;
            if (!entry.valid)
                row.secondary = "Invalid";
        }
        view.assetTitle = asset ? asset->displayName : "None";
        if (!asset)
            view.previewMessage =
                assets.empty() ? "No asset manifests found in resources/assets" : "No matching assets";
        else if (!asset->valid)
            view.previewMessage = asset->error;
        else
            view.previewMessage = previewCoordinator.assetError(asset->manifestPath);
        view.canPlace = asset && asset->valid && view.previewMessage.empty();
        view.status = asset ? asset->manifestPath : "";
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
        view.effects = effectRows;
        for (auto& row : view.effects)
            row.selected = row.id == view.particlePath;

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
        const auto                         projectDirectory = ParticleEditorSession::projectDirectory();
        std::vector<std::filesystem::path> roots{"resources/particles", "../resources/particles", projectDirectory};
        std::error_code                    error;
        if (!std::filesystem::equivalent(projectDirectory, "../../resources/particles", error))
            roots.emplace_back("../../resources/particles");
        particleFiles.refresh(roots);

        std::vector<std::string> effectPaths;
        for (const auto& file : particleFiles.files())
            effectPaths.push_back(file.generic_string());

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

        if (std::ranges::equal(effectPaths, effectRows, {}, {}, &ToolSelectableRowData::id))
            return;

        effectRows.clear();
        effectRows.reserve(effectPaths.size());
        for (const auto& path : effectPaths)
        {
            std::filesystem::path label(path);
            label.replace_extension();
            if (path.starts_with("resources/particles/"))
                label = label.lexically_relative("resources/particles");
            else if (const auto relative = label.lexically_relative(projectDirectory);
                     !relative.empty() && *relative.begin() != "..")
                label = "Project" / relative;
            effectRows.push_back({path, label.generic_string()});
        }
    }

} // namespace gts::tools
