#include "EngineToolPreviewCoordinator.h"
#include "AssetBrowserSession.h"
#include "AssetPreviewWorld.h"
#include "ParticleEditorSession.h"
#include "ParticlePreviewWorld.hpp"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EditorPreviewRenderData.h"
#include "EngineToolInputCaptureSystem.h"
#include "RenderingControllerContext.h"
#include "UiControllerContext.h"
#include "UiNode.h"
#include "UiSystem.h"
#include "TimeContext.h"
#include <algorithm>
#include <cmath>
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
        particlePreviewTexture = 0;
        assetPreviewTexture    = 0;
    }

    void EngineToolPreviewCoordinator::resetParticlePreview()
    {
        particlePreviewWorld->resetSimulation();
    }

    void EngineToolPreviewCoordinator::resetAssetPreviewTexture()
    {
        assetPreviewTexture = 0;
    }

    texture_id_type EngineToolPreviewCoordinator::particleTexture() const
    {
        return particlePreviewTexture;
    }

    texture_id_type EngineToolPreviewCoordinator::assetTexture() const
    {
        return assetPreviewTexture;
    }

    void EngineToolPreviewCoordinator::syncParticle(const EcsControllerContext&  ctx,
                                                    const ParticleEditorSession& session)
    {
        if (!session.hasAsset() || session.path().empty())
            return;
        particlePreviewWorld->ensure(gts::rendering::controllerContext(ctx).resources);
        particlePreviewWorld->syncAsset(session.path(), session.asset(), session.timeScale(), session.isPaused());
    }

    void EngineToolPreviewCoordinator::publish(const EcsControllerContext&  ctx,
                                               ToolWorkspace                activeWorkspace,
                                               UiHandle                     particlePreviewImage,
                                               UiHandle                     assetPreviewImage,
                                               const ParticleEditorSession& particleSession,
                                               const AssetBrowserSession&   assetSession)
    {
        UiHandle                 image;
        const AssetBrowserEntry* asset = nullptr;
        switch (activeWorkspace)
        {
        case ToolWorkspace::Particles:
            if (!particleSession.hasAsset() || particleSession.path().empty())
            {
                clearPreviewRender(ctx.world);
                particlePreviewTexture = 0;
                return;
            }
            image = particlePreviewImage;
            break;
        case ToolWorkspace::Assets:
            asset = assetSession.selected();
            if (asset == nullptr || !asset->valid || gts::rendering::controllerContext(ctx).resources == nullptr)
            {
                clearPreviewRender(ctx.world);
                assetPreviewTexture = 0;
                return;
            }
            assetPreviewWorld->ensure(gts::rendering::controllerContext(ctx).resources);
            assetPreviewWorld->syncAsset(asset->manifestPath, asset->manifest);
            image = assetPreviewImage;
            break;
        case ToolWorkspace::World:
        default:
            clearPreviewRender(ctx.world);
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
        const auto*             inputCapture = EngineToolInputCaptureSystem::current(ctx.world);
        EditorPreviewRenderData data;
        if (activeWorkspace == ToolWorkspace::Assets)
            data = assetPreviewWorld->buildFrame(deltaSeconds, width, height, inputCapture);
        else
            data = particlePreviewWorld->buildFrame(particleSession.asset(),
                                                    deltaSeconds,
                                                    particleSession.isPlaying(),
                                                    particleSession.timeScale(),
                                                    width,
                                                    height,
                                                    inputCapture);
        data.colorTextureID = previousTexture;
        auto& component     = ctx.world.hasAny<EditorPreviewRenderComponent>()
                                  ? ctx.world.getSingleton<EditorPreviewRenderComponent>()
                                  : ctx.world.createSingleton<EditorPreviewRenderComponent>();
        component.data      = std::move(data);
        if (activeWorkspace == ToolWorkspace::Assets)
            assetPreviewTexture = component.data.enabled ? component.data.colorTextureID : 0;
        else
            particlePreviewTexture = component.data.colorTextureID;
    }
} // namespace gts::tools
