#pragma once
#include <array>
#include <limits>
#include <vector>
#include "UiHandle.h"
#include "UiMountTypes.h"
#include "ECSControllerSystem.h"
#include "Entity.h"
#include "EngineGizmoStateComponent.h"
#include "GlmConfig.h"
class ECSWorld;
struct TransformComponent;
class UiSystem;
namespace gts::tools
{
    struct EngineToolWorkspaceComponent;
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

        UiMountId             overlay = UI_INVALID_MOUNT;
        std::vector<UiHandle> lines;

        void hideGizmo(UiSystem& ui);

        void drawGizmo(UiSystem&                           ui,
                       const EngineToolWorkspaceComponent& viewport,
                       const glm::mat4&                    viewProjection,
                       const EngineGizmoStateComponent&    gizmo,
                       const glm::mat4&                    worldMatrix);

        static EngineGizmoAxis
        pickAxis(const EngineGizmoStateComponent& gizmo, const glm::mat4& worldMatrix, const EngineToolPickRay& ray);

        static void beginDrag(EngineGizmoStateComponent&       gizmo,
                              const glm::mat4&                 worldMatrix,
                              const EngineToolPickRay&         ray,
                              Entity                           entity);

        static void updateDrag(ECSWorld&                  world,
                               EngineGizmoStateComponent& gizmo,
                               Entity                     entity,
                               TransformComponent&        transform,
                               const glm::vec3&           localPivot,
                               const EngineToolPickRay&   ray);
    };
} // namespace gts::tools
