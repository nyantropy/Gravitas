#pragma once
#include "ResourceTypes.h"
#include "ToolWorkspace.h"
#include "UiHandle.h"
#include <memory>
#include <string>
class ECSWorld;
struct EcsControllerContext;
namespace gts::rendering
{
    struct RendererExecutionInputs;
}
namespace gts::tools
{
    struct EngineToolInputCaptureComponent;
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
        void                          resetAssetPreview();
        texture_id_type               texture() const;
        std::string                   assetError(const std::string& manifestPath) const;
        void syncParticle(const EcsControllerContext& ctx, const ParticleEditorSession& session);
        void publish(const EcsControllerContext&            ctx,
                     ToolWorkspace                          activeWorkspace,
                     UiHandle                               image,
                     const EngineToolInputCaptureComponent& inputCapture,
                     const ParticleEditorSession&           particleSession,
                     const AssetBrowserSession&             assetSession);

        private:
        std::unique_ptr<ParticlePreviewWorld> particlePreviewWorld;
        std::unique_ptr<AssetPreviewWorld>    assetPreviewWorld;
        texture_id_type                       previewTexture = 0;
        std::string                           failedManifest;
        std::string                           previewError;
    };
} // namespace gts::tools
