#include "EngineToolPreviewCoordinator.h"
#include "AssetBrowserSession.h"
#include "AssetPreviewWorld.h"
#include "ParticleEditorSession.h"
#include "ParticlePreviewWorld.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include "UiNode.h"
#include "UiSystem.h"
#include "TimeContext.h"
#include <algorithm>
#include <cmath>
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

    EngineToolPreviewCoordinator::EngineToolPreviewCoordinator(const gts::rendering::RendererExecutionInputs& execution)
        : particlePreviewWorld(std::make_unique<ParticlePreviewWorld>(execution)),
          assetPreviewWorld(std::make_unique<AssetPreviewWorld>(execution))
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

    void EngineToolPreviewCoordinator::syncParticle(const EcsControllerContext&  ctx,
                                                    const ParticleEditorSession& session)
    {
        if (!session.hasAsset() || session.path().empty())
            return;
        particlePreviewWorld->ensure(gts::rendering::controllerContext(ctx).resources);
        particlePreviewWorld->syncAsset(session.path(), session.asset(), session.timeScale(), session.isPaused());
    }

    void EngineToolPreviewCoordinator::publish(const EcsControllerContext&            ctx,
                                               ToolWorkspace                          activeWorkspace,
                                               UiHandle                               image,
                                               const EngineToolInputCaptureComponent& inputCapture,
                                               const ParticleEditorSession&           particleSession,
                                               const AssetBrowserSession&             assetSession)
    {
        const AssetBrowserEntry* asset = nullptr;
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
            if (!asset || !asset->valid || !gts::rendering::controllerContext(ctx).resources)
            {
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
            assetPreviewWorld->ensure(gts::rendering::controllerContext(ctx).resources);
            break;
        case ToolWorkspace::World:
        default:
            clear(ctx.world);
            return;
        }

        uint32_t width  = 320;
        uint32_t height = 240;
        if (const auto* ui = gts::ui::controllerContext(ctx).ui)
        {
            if (const UiNode* node = ui->findNode(image))
            {
                const auto& rendering = gts::rendering::controllerContext(ctx);
                width  = std::max(1u,
                                  static_cast<uint32_t>(std::round(node->computedLayout.bounds.width *
                                                                   std::max(1.0f, rendering.windowPixelWidth))));
                height = std::max(1u,
                                  static_cast<uint32_t>(std::round(node->computedLayout.bounds.height *
                                                                   std::max(1.0f, rendering.windowPixelHeight))));
            }
        }
        const texture_id_type previousTexture =
            ctx.world.hasAny<EditorPreviewRenderComponent>()
                ? ctx.world.getSingleton<EditorPreviewRenderComponent>().data.colorTextureID
                : 0;
        const float             deltaSeconds = ctx.time == nullptr ? 1.0f / 60.0f : ctx.time->unscaledDeltaTime;
        EditorPreviewRenderData data;
        if (asset)
        {
            try
            {
                assetPreviewWorld->syncAsset(asset->manifestPath, asset->manifest);
                data = assetPreviewWorld->buildFrame(deltaSeconds, width, height, &inputCapture);
            }
            catch (const std::runtime_error& error)
            {
                // A failed load may leave a partially installed entity. Retry on explicit selection.
                assetPreviewWorld->destroy();
                clearPreviewRender(ctx.world);
                previewTexture = 0;
                failedManifest = asset->manifestPath;
                previewError =
                    std::string("Preview unavailable\n") + error.what() + "\nSelect the asset again to retry.";
                return;
            }
        }
        else
            data = particlePreviewWorld->buildFrame(particleSession.asset(),
                                                    deltaSeconds,
                                                    particleSession.isPlaying(),
                                                    particleSession.timeScale(),
                                                    width,
                                                    height,
                                                    &inputCapture);
        data.colorTextureID = previousTexture;
        auto& component     = ctx.world.hasAny<EditorPreviewRenderComponent>()
                                  ? ctx.world.getSingleton<EditorPreviewRenderComponent>()
                                  : ctx.world.createSingleton<EditorPreviewRenderComponent>();
        component.data      = std::move(data);
        previewTexture      = component.data.enabled ? component.data.colorTextureID : 0;
    }
} // namespace gts::tools
