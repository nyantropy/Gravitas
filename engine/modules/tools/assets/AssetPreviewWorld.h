#pragma once
#include "ToolExecutionInputs.h"
#include "AssetManifest.h"
#include "ECSWorld.h"
#include "RenderPipeline.h"
#include "EngineToolViewportCameraControl.h"
#include <cstdint>
#include <string>
#include <vector>
struct EditorPreviewRenderData;
struct TransformComponent;
struct EcsControllerContext;
namespace gts::tools
{
    class AssetPreviewWorld
    {
        public:
        explicit AssetPreviewWorld(const ToolPreviewInputs& inputs);

        ~AssetPreviewWorld();
        AssetPreviewWorld(const AssetPreviewWorld&)            = delete;
        AssetPreviewWorld& operator=(const AssetPreviewWorld&) = delete;

        void ensure();

        void destroy();

        void
        syncAsset(const EcsControllerContext& context, const std::string& manifestPath, const AssetManifest& manifest);

        EditorPreviewRenderData buildFrame(float                                  dt,
                                           uint32_t                               width,
                                           uint32_t                               height,
                                           const EngineToolInputCaptureComponent* inputCapture = nullptr);

        private:
        struct FramedBounds;

        ToolPreviewInputs                       inputs;
        ECSWorld                                world;
        RenderPipeline                          renderPipeline;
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
