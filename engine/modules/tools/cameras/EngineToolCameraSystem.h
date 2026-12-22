#pragma once
#include "ECSControllerSystem.h"
#include "Entity.h"
#include "GlmConfig.h"
class ECSWorld;
namespace gts::tools
{
    struct EngineToolCameraStateComponent;
    struct EngineToolInputCaptureComponent;
} // namespace gts::tools
namespace gts::tools
{
    class EngineToolCameraSystem : public ECSControllerSystem
    {
        private:
        static constexpr float MOVE_SPEED         = 11.25f;
        static constexpr float ROTATE_SPEED       = glm::radians(90.0f);
        static constexpr float MOUSE_LOOK_SPEED   = 0.0025f;
        static constexpr float MOUSE_PAN_SPEED    = 0.0120f;
        static constexpr float SCROLL_DOLLY_SPEED = 1.85f;
        static constexpr float MIN_PITCH          = glm::radians(-89.0f);
        static constexpr float MAX_PITCH          = glm::radians(89.0f);

        static Entity createToolCameraEntity(ECSWorld& world, float aspectRatio);

        static void ensureToolCameraState(ECSWorld& world, float aspectRatio);

        public:
        void update(const EcsControllerContext& ctx) override;

        private:
        float       yaw             = 0.0f;
        float       pitch           = 0.0f;
        bool        mouseLookReady  = false;
        bool        orbitDragActive = false;
        bool        panDragActive   = false;

        static bool isValidCameraEntity(ECSWorld& world, Entity entity);

        static glm::vec3 safeForward(const glm::vec3& value);

        void activate(ECSWorld& world, EngineToolCameraStateComponent& state);

        void deactivate(ECSWorld& world, EngineToolCameraStateComponent& state, float aspectRatio);

        void updateActiveToolCamera(const EcsControllerContext&     ctx,
                                    EngineToolCameraStateComponent& state,
                                    float                           aspectRatio);

        void updateViewportDragState(const EngineToolInputCaptureComponent* capture);

        void updateMouseLook(const EngineToolInputCaptureComponent* capture);
    };
} // namespace gts::tools
