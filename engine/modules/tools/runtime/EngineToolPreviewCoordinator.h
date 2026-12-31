#pragma once
#include <span>
#include "ResourceTypes.h"
#include <memory>
#include <string>
class ECSWorld;
struct EcsControllerContext;
namespace gts::tools
{
    struct EngineToolInputCaptureComponent;
    struct ToolPreviewInputs;
    struct ToolCommand;
    struct ToolShellView;
    struct AssetDocument;
    struct AssetDrag;
    struct AssetPreviewPlayback;
    class AssetPreviewWorld;
    class ParticleEditorSession;
    class ParticlePreviewWorld;
    class EngineToolPreviewCoordinator
    {
        public:
        explicit EngineToolPreviewCoordinator(const ToolPreviewInputs& preview);
        ~EngineToolPreviewCoordinator();
        EngineToolPreviewCoordinator(EngineToolPreviewCoordinator&&) noexcept;
        EngineToolPreviewCoordinator& operator=(EngineToolPreviewCoordinator&&) noexcept;
        void                          destroy();
        void                          clear(ECSWorld& world);
        void                          resetParticlePreview();
        void                          resetAssetPreview(bool discardWorld = false);
        texture_id_type               texture() const;
        std::string                   assetError(const std::string& manifestPath) const;
        AssetPreviewPlayback          assetPlayback(const AssetDocument* asset) const;
        void applyAssetCommand(ECSWorld& world, const AssetDocument* asset, const ToolCommand& command);

        void publish(const EcsControllerContext&            ctx,
                     AssetDocument*                         asset,
                     const EngineToolInputCaptureComponent& inputCapture,
                     ParticleEditorSession*                 effect,
                     ToolShellView&                         view,
                     const AssetDrag&                       dragging,
                     std::span<const ToolCommand>           commands);

        private:
        void syncParticle(const ParticleEditorSession& session);
        void failAsset(ECSWorld& world, const std::string& manifestPath, const std::string& message);

        std::unique_ptr<ParticlePreviewWorld> particlePreviewWorld;
        std::unique_ptr<AssetPreviewWorld>    assetPreviewWorld;
        texture_id_type                       previewTexture = 0;
        std::string                           failedManifest;
        std::string                           previewError;
    };
} // namespace gts::tools
