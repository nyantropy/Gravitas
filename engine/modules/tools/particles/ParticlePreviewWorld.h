#pragma once
#include "RendererExecutionInputs.h"
#include "ECSWorld.h"
#include "RenderPipeline.h"
#include "EngineToolViewportCameraControl.h"
#include <cstdint>
#include <string>
class IResourceProvider;
struct ParticleEffectAsset;
struct EditorPreviewRenderData;
namespace gts::tools
{
    class ParticlePreviewWorld
    {
        public:
        explicit ParticlePreviewWorld(gts::rendering::RendererExecutionInputs inExecution);

        ~ParticlePreviewWorld();

        void ensure(IResourceProvider* resources);

        void destroy();

        void syncAsset(const std::string& path, const ParticleEffectAsset& asset);

        void resetSimulation();

        EditorPreviewRenderData buildFrame(const ParticleEffectAsset&             asset,
                                           float                                  dt,
                                           bool                                   playing,
                                           float                                  playbackTimeScale,
                                           uint32_t                               width,
                                           uint32_t                               height,
                                           const EngineToolInputCaptureComponent* inputCapture = nullptr);

        private:
        gts::rendering::RendererExecutionInputs execution;
        ECSWorld                                world;
        RenderPipeline                          renderPipeline;
        IResourceProvider*                      resourceProvider = nullptr;
        Entity                                  cameraEntity     = INVALID_ENTITY;
        Entity                                  effectEntity     = INVALID_ENTITY;
        bool                                    resetPending     = true;
        std::string                             currentPath;
        EngineToolOrbitCameraState              cameraState;
        bool                                    installed = false;
        uint64_t                                frame     = 0;

        void createCamera();

    };
} // namespace gts::tools
