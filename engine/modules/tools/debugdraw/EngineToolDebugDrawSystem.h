#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include "BoundsComponent.h"
#include "DebugDrawPrimitives.h"
#include "DebugDrawQueueComponent.h"
#include "ECSControllerSystem.h"
#include "Entity.h"
#include "GlmConfig.h"
class ECSWorld;
struct CameraDescriptionComponent;
namespace gts::debugdraw
{
    struct DebugDrawSettingsComponent;
}
namespace gts::tools
{
    struct EngineToolStateComponent;
}

namespace gts::tools
{
    class EngineToolDebugDrawSystem : public ECSControllerSystem
    {
        public:
        void update(const EcsControllerContext& ctx) override;

        private:
        struct CachedBoundsLines
        {
            glm::mat4                                     worldMatrix = glm::mat4(1.0f);
            BoundsComponent                               bounds;
            gts::debugdraw::DebugDrawColor                color     = gts::debugdraw::DebugDrawColor::Grey;
            float                                         thickness = 0.0f;
            std::array<gts::debugdraw::DebugDrawLine, 12> lines{};
            size_t                                        lineCount     = 0;
            size_t                                        signature     = 0;
            uint64_t                                      lastSeenFrame = 0;
            bool                                          valid         = false;
        };

        std::unordered_map<EntityId, CachedBoundsLines> boundsLineCache;
        uint64_t                                        boundsCacheFrame = 0;

        void drawAllBounds(ECSWorld&                                world,
                           gts::debugdraw::DebugDrawQueueComponent& queue,
                           const EngineToolStateComponent&          state,
                           float                                    thickness);

        static void drawSelectedBounds(ECSWorld&                                world,
                                       gts::debugdraw::DebugDrawQueueComponent& queue,
                                       const EngineToolStateComponent&          state,
                                       float                                    thickness);

        static void drawCameras(ECSWorld& world, const EngineToolStateComponent& state, float thickness);

        static gts::debugdraw::DebugDrawColor cameraDebugColor(ECSWorld&                         world,
                                                               const EngineToolStateComponent&   state,
                                                               Entity                            entity,
                                                               const CameraDescriptionComponent& camera);

        static bool isCurrentViewCamera(ECSWorld& world, Entity entity);

        static void drawCameraMarker(ECSWorld&                         world,
                                     const glm::vec3&                  position,
                                     const CameraDescriptionComponent& camera,
                                     gts::debugdraw::DebugDrawColor    color,
                                     float                             thickness);

        static void drawSelectedAxes(ECSWorld&                                         world,
                                     const EngineToolStateComponent&                   state,
                                     const gts::debugdraw::DebugDrawSettingsComponent& settings,
                                     float                                             thickness);

        static bool gizmoOwnsSelectedAxes(ECSWorld& world, const EngineToolStateComponent& state);

        static glm::vec3 safeNormalized(const glm::vec3& value, const glm::vec3& fallback);

        static void drawPickRay(ECSWorld& world, const gts::debugdraw::DebugDrawSettingsComponent& settings);

        void appendCachedBounds(gts::debugdraw::DebugDrawQueueComponent& queue,
                                Entity                                   entity,
                                const glm::mat4&                         worldMatrix,
                                const BoundsComponent&                   bounds,
                                gts::debugdraw::DebugDrawColor           color,
                                float                                    thickness);

        void pruneBoundsCache();
    };
} // namespace gts::tools
