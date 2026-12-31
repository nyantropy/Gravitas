#include "EngineToolPreviewCoordinator.h"
#include "AssetBrowserSession.h"
#include "AssetPreviewWorld.h"
#include "DebugDrawSettingsComponent.h"
#include "ColliderShape.h"
#include "ParticleEditorSession.h"
#include "ParticlePreviewWorld.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "RenderingControllerContext.h"
#include "TimeContext.h"
#include "ToolCommand.h"
#include <cstdint>
#include <exception>
#include <span>
#include <stdexcept>
#include <utility>

namespace gts::tools
{
    namespace
    {
        void clearPreviewRender(ECSWorld& world)
        {
            if (world.hasAny<EditorPreviewRenderComponent>())
                world.getSingleton<EditorPreviewRenderComponent>().data.enabled = false;
        }
    } // namespace

    EngineToolPreviewCoordinator::EngineToolPreviewCoordinator(const ToolPreviewInputs& preview)
        : particlePreviewWorld(std::make_unique<ParticlePreviewWorld>(preview)),
          assetPreviewWorld(std::make_unique<AssetPreviewWorld>(preview))
    {
    }
    EngineToolPreviewCoordinator::~EngineToolPreviewCoordinator()                                       = default;
    EngineToolPreviewCoordinator::EngineToolPreviewCoordinator(EngineToolPreviewCoordinator&&) noexcept = default;
    EngineToolPreviewCoordinator&
    EngineToolPreviewCoordinator::operator=(EngineToolPreviewCoordinator&&) noexcept = default;

    void EngineToolPreviewCoordinator::destroy()
    {
        particlePreviewWorld->destroy();
        assetPreviewWorld->destroy();
    }

    void EngineToolPreviewCoordinator::clear(ECSWorld& world)
    {
        clearPreviewRender(world);
        resetAssetPreview();
    }

    void EngineToolPreviewCoordinator::resetParticlePreview()
    {
        particlePreviewWorld->resetSimulation();
    }

    void EngineToolPreviewCoordinator::resetAssetPreview()
    {
        previewTexture = 0;
        failedManifest.clear();
        previewError.clear();
    }

    texture_id_type EngineToolPreviewCoordinator::texture() const
    {
        return previewTexture;
    }

    std::string EngineToolPreviewCoordinator::assetError(const std::string& manifestPath) const
    {
        return manifestPath == failedManifest ? previewError : std::string{};
    }

    AssetPreviewPlayback EngineToolPreviewCoordinator::assetPlayback(const AssetDocument* asset) const
    {
        if (!asset || !asset->valid || !assetPreviewWorld->matches(asset->manifestPath, asset->manifest))
            return {};
        return assetPreviewWorld->playback();
    }

    void EngineToolPreviewCoordinator::applyAssetCommand(ECSWorld&            world,
                                                         const AssetDocument* asset,
                                                         const ToolCommand&   command)
    {
        if (!asset || !asset->valid || !assetPreviewWorld->matches(asset->manifestPath, asset->manifest))
            return;
        auto       playback = assetPreviewWorld->playback();
        const bool tune     = command.type == ToolCommandType::EnableAssetCloth ||
                              command.type == ToolCommandType::ResetAssetCloth ||
                              command.type == ToolCommandType::TuneAssetCloth;
        if (tune || command.type == ToolCommandType::ShowAssetCloth ||
            command.type == ToolCommandType::SetAssetClothView || command.type == ToolCommandType::ShiftAssetCloth)
        {
            if (asset->manifestPath != command.value || command.index != playback.clothSelection)
                return;
            if (tune)
            {
                if (!playback.clothSelection)
                    return;
                auto& settings = playback.clothSettings;
                if (command.type == ToolCommandType::EnableAssetCloth)
                    settings.enabled = command.boolValue;
                else if (command.type == ToolCommandType::TuneAssetCloth)
                    settings.*ClothParameters[command.uintValue].member = command.floatValue;
                assetPreviewWorld->tuneCloth(settings, command.type == ToolCommandType::ResetAssetCloth);
                return;
            }
            if (command.type == ToolCommandType::ShowAssetCloth)
                playback.clothSelection = command.uintValue;
            else if (command.type == ToolCommandType::SetAssetClothView)
                playback.clothView = static_cast<ClothView>(command.uintValue);
            else
                playback.clothShift = command.floatValue;
            assetPreviewWorld->showCloth(playback.clothSelection, playback.clothView, playback.clothShift);
            return;
        }

        // A queued edit belongs to the clip shown when the control received input.
        if (playback.clips.empty() || command.index != playback.selected)
            return;

        try
        {
            switch (command.type)
            {
            case ToolCommandType::SelectAssetClip:
                assetPreviewWorld->selectClip(command.uintValue);
                break;
            case ToolCommandType::ToggleAssetPlayback:
                assetPreviewWorld->togglePlayback(command.boolValue);
                break;
            case ToolCommandType::StepAssetPreview:
                assetPreviewWorld->stepSample(command.boolValue);
                break;
            case ToolCommandType::SeekAssetPreview:
                assetPreviewWorld->seek(command.floatValue);
                break;
            default:
                break;
            }
        }
        catch (const std::runtime_error& error)
        {
            failAsset(world, asset->manifestPath, error.what());
        }
    }

    void EngineToolPreviewCoordinator::failAsset(ECSWorld&          world,
                                                 const std::string& manifestPath,
                                                 const std::string& message)
    {
        // A failed load may leave a partially installed entity. Retry on explicit selection.
        assetPreviewWorld->destroy();
        clearPreviewRender(world);
        previewTexture = 0;
        failedManifest = manifestPath;
        previewError   = "Preview unavailable\n" + message + "\nSelect the asset again to retry.";
    }

    void EngineToolPreviewCoordinator::syncParticle(const ParticleEditorSession& session)
    {
        if (!session.hasAsset() || session.path().empty())
            return;
        particlePreviewWorld->ensure();
        particlePreviewWorld->syncAsset(session.path(), session.asset());
    }

    void EngineToolPreviewCoordinator::publish(const EcsControllerContext&            ctx,
                                               ToolWorkspace                          activeWorkspace,
                                               const EngineToolInputCaptureComponent& inputCapture,
                                               ParticleEditorSession&                 particleSession,
                                               AssetBrowserSession&                   assetSession)
    {
        AssetDocument* asset = nullptr;
        switch (activeWorkspace)
        {
        case ToolWorkspace::Particles:
            if (!particleSession.hasAsset() || particleSession.path().empty())
            {
                clearPreviewRender(ctx.world);
                previewTexture = 0;
                return;
            }
            break;
        case ToolWorkspace::Assets:
            asset = assetSession.selected();
            if (!asset || !asset->valid)
            {
                assetPreviewWorld->clearAsset();
                clear(ctx.world);
                return;
            }
            if (asset->manifestPath == failedManifest)
            {
                clearPreviewRender(ctx.world);
                previewTexture = 0;
                return;
            }
            if (!failedManifest.empty())
                resetAssetPreview();
            break;
        case ToolWorkspace::World:
        default:
            clear(ctx.world);
            return;
        }

        const auto&           pane     = gts::rendering::controllerContext(ctx).sceneViewport;
        const auto            viewport = RenderViewportRect::full(pane.width, pane.height);
        const texture_id_type previousTexture =
            ctx.world.hasAny<EditorPreviewRenderComponent>()
                ? ctx.world.getSingleton<EditorPreviewRenderComponent>().data.colorTextureID
                : 0;
        auto* const             jobs         = ctx.frameData.get<gts::JobSystem*>();
        const float             deltaSeconds = ctx.time == nullptr ? 1.0f / 60.0f : ctx.time->unscaledDeltaTime;
        EditorPreviewRenderData data;
        if (asset)
        {
            try
            {
                assetPreviewWorld->ensure(ctx);
                if (asset->prefab)
                    assetPreviewWorld->syncPrefab(ctx, *asset);
                else
                {
                    assetPreviewWorld->syncAsset(ctx, asset->manifestPath, asset->manifest);
                    assetPreviewWorld->syncAppearance(
                        asset->appearances(), asset->selectedAppearance().name, asset->preview);
                }
                const auto&                             settings  = debugdraw::ensureSettings(ctx.world);
                const auto&                             highlight = settings.colliderHighlight;
                std::span<const physics::ColliderShape> shapes;
                if (settings.enabled && settings.assetColliders)
                    shapes = asset->colliders();
                const auto selected = highlight.manifest == asset->manifestPath ? highlight.shape : 0;
                data                = assetPreviewWorld->buildFrame(
                    asset->camera, deltaSeconds, viewport, shapes, selected, jobs, inputCapture);
            }
            catch (const std::exception& error)
            {
                failAsset(ctx.world, asset->manifestPath, error.what());
                return;
            }
        }
        else
            data = particlePreviewWorld->buildFrame(particleSession.camera,
                                                    particleSession.asset(),
                                                    deltaSeconds,
                                                    particleSession.isPlaying(),
                                                    particleSession.timeScale(),
                                                    viewport,
                                                    jobs,
                                                    &inputCapture);
        data.colorTextureID = previousTexture;
        auto& component     = ctx.world.hasAny<EditorPreviewRenderComponent>()
                                  ? ctx.world.getSingleton<EditorPreviewRenderComponent>()
                                  : ctx.world.createSingleton<EditorPreviewRenderComponent>();
        component.data      = std::move(data);
        previewTexture      = component.data.enabled ? component.data.colorTextureID : 0;
    }
} // namespace gts::tools
