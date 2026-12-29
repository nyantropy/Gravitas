#pragma once
#include "ToolExecutionInputs.h"
#include "ECSWorld.h"
#include "RenderPipeline.h"
#include "EngineToolViewportCameraControl.h"
#include <cstdint>
#include <string>
struct ParticleEffectAsset;
struct EditorPreviewRenderData;
struct RenderViewportRect;
namespace gts
{
    class JobSystem;
}

namespace gts::tools
{
    class ParticlePreviewWorld
    {
        public:
        explicit ParticlePreviewWorld(const ToolPreviewInputs& inputs);

        ~ParticlePreviewWorld();

        void ensure();

        void destroy();

        void syncAsset(const std::string& path, const ParticleEffectAsset& asset);

        void resetSimulation();

        EditorPreviewRenderData buildFrame(const ParticleEffectAsset&             asset,
                                           float                                  dt,
                                           bool                                   playing,
                                           float                                  playbackTimeScale,
                                           const RenderViewportRect&              viewport,
                                           gts::JobSystem*                        jobs,
                                           const EngineToolInputCaptureComponent* inputCapture = nullptr);

        private:
        ToolPreviewInputs                       inputs;
        ECSWorld                                world;
        RenderPipeline                          renderPipeline;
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
