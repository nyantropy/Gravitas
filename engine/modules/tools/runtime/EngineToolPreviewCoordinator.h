#pragma once
#include "ResourceTypes.h"
#include "ToolWorkspace.h"
#include "UiHandle.h"
#include <memory>
class ECSWorld;
struct EcsControllerContext;
namespace gts::rendering
{
    struct RendererExecutionInputs;
}
namespace gts::tools
{
    class AssetBrowserSession;
    class AssetPreviewWorld;
    class ParticleEditorSession;
    class ParticlePreviewWorld;
    class EngineToolPreviewCoordinator
    {
        public:
        explicit EngineToolPreviewCoordinator(const gts::rendering::RendererExecutionInputs& execution);
        ~EngineToolPreviewCoordinator();
        EngineToolPreviewCoordinator(EngineToolPreviewCoordinator&&) noexcept;
        EngineToolPreviewCoordinator& operator=(EngineToolPreviewCoordinator&&) noexcept;
        void                          destroy();
        void                          clear(ECSWorld& world);
        void                          resetParticlePreview();
        void                          resetAssetPreviewTexture();
        texture_id_type               particleTexture() const;
        texture_id_type               assetTexture() const;
        void syncParticle(const EcsControllerContext& ctx, const ParticleEditorSession& session);
        void publish(const EcsControllerContext&  ctx,
                     ToolWorkspace                activeWorkspace,
                     UiHandle                     particlePreviewImage,
                     UiHandle                     assetPreviewImage,
                     const ParticleEditorSession& particleSession,
                     const AssetBrowserSession&   assetSession);

        private:
        std::unique_ptr<ParticlePreviewWorld> particlePreviewWorld;
        std::unique_ptr<AssetPreviewWorld>    assetPreviewWorld;
        texture_id_type                       particlePreviewTexture = 0;
        texture_id_type                       assetPreviewTexture    = 0;
    };
} // namespace gts::tools
