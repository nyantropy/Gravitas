#pragma once
#include "RendererExecutionInputs.h"
#include "AssetManifest.h"
#include "ECSWorld.h"
#include "RenderPipeline.h"
#include "EngineToolViewportCameraControl.h"
#include <cstdint>
#include <string>
#include <vector>
class IResourceProvider;
struct EditorPreviewRenderData;
struct TransformComponent;
struct EcsControllerContext;
namespace gts::tools
{
    class AssetPreviewWorld
    {
        public:
        explicit AssetPreviewWorld(gts::rendering::RendererExecutionInputs inExecution);

        ~AssetPreviewWorld();
        AssetPreviewWorld(const AssetPreviewWorld&)            = delete;
        AssetPreviewWorld& operator=(const AssetPreviewWorld&) = delete;

        // The borrowed provider must outlive the installed preview world.
        void ensure(IResourceProvider* resources);

        void destroy();

        void
        syncAsset(const EcsControllerContext& context, const std::string& manifestPath, const AssetManifest& manifest);

        EditorPreviewRenderData buildFrame(float                                  dt,
                                           uint32_t                               width,
                                           uint32_t                               height,
                                           const EngineToolInputCaptureComponent* inputCapture = nullptr);

        private:
        struct FramedBounds;

        gts::rendering::RendererExecutionInputs execution;
        ECSWorld                                world;
        RenderPipeline                          renderPipeline;
        IResourceProvider*                      resourceProvider = nullptr;
        Entity                                  cameraEntity     = INVALID_ENTITY;
        Entity                                  assetEntity      = INVALID_ENTITY;
        AssetManifest                           currentManifest;
        std::string                             currentManifestPath;
        EngineToolOrbitCameraState              cameraState;
        bool                                    installed = false;
        uint64_t                                frame     = 0;

        void createCamera();

        static TransformComponent assetTransform(const AssetManifest& manifest);

        static FramedBounds framedBounds(const AssetManifest& manifest);

        bool entityAlive(Entity entity) const;
    };
} // namespace gts::tools
