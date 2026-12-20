#pragma once
#include <array>
#include <limits>
#include "ECSControllerSystem.h"
#include "Entity.h"
#include "EngineGizmoStateComponent.h"
#include "GlmConfig.h"
class ECSWorld;
struct TransformComponent;
namespace gts::debugdraw
{
    enum class DebugDrawColor;
}
namespace gts::tools
{
    struct EngineToolInputCaptureComponent;
    struct EngineToolPickRay;
} // namespace gts::tools

namespace gts::tools
{
    class EngineGizmoSystem : public ECSControllerSystem
    {
        public:
        void update(const EcsControllerContext& ctx) override;

        private:
        static constexpr EntityId InvalidEntityId = std::numeric_limits<EntityId>::max();

        static bool isDragging(const EngineGizmoStateComponent& gizmo);

        static void clearDrag(EngineGizmoStateComponent& gizmo);

        static glm::vec3 safeAxis(const glm::vec3& axis, const glm::vec3& fallback);

        static std::array<glm::vec3, 3> axisDirections(const EngineGizmoStateComponent& gizmo,
                                                       const glm::mat4&                 worldMatrix);

        static glm::vec3
        axisDirection(const EngineGizmoStateComponent& gizmo, const glm::mat4& worldMatrix, EngineGizmoAxis axis);

        static gts::debugdraw::DebugDrawColor axisColor(EngineGizmoAxis axis);

        static void drawGizmo(ECSWorld& world, const EngineGizmoStateComponent& gizmo, const glm::mat4& worldMatrix);

        static EngineGizmoAxis
        pickAxis(const EngineGizmoStateComponent& gizmo, const glm::mat4& worldMatrix, const EngineToolPickRay& ray);

        static void beginDrag(EngineGizmoStateComponent&       gizmo,
                              EngineToolInputCaptureComponent& capture,
                              const glm::mat4&                 worldMatrix,
                              const EngineToolPickRay&         ray,
                              Entity                           entity);

        static void updateDrag(ECSWorld&                              world,
                               EngineGizmoStateComponent&             gizmo,
                               const EngineToolInputCaptureComponent& capture,
                               Entity                                 entity,
                               TransformComponent&                    transform,
                               const EngineToolPickRay&               ray);
    };
} // namespace gts::tools
