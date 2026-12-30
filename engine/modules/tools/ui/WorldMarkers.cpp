#include "WorldMarkers.h"

#include <algorithm>
#include <cmath>
#include "ActiveCameraViewStateComponent.h"
#include "ECSControllerSystem.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolSelectionHelpers.h"
#include "HiddenVisualComponent.h"
#include "PointLightComponent.h"
#include "RenderingControllerContext.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    std::vector<WorldMarker>
    projectWorldMarkers(const EcsControllerContext& ctx, debugdraw::WorldOverlays overlays, Entity selected)
    {
        std::vector<WorldMarker> markers;
        auto&                    world = ctx.world;
        if (!overlays[debugdraw::Lights] || !world.hasAny<ActiveCameraViewStateComponent>())
            return markers;
        const auto&     camera   = world.getSingleton<ActiveCameraViewStateComponent>();
        const auto&     viewport = rendering::controllerContext(ctx).sceneViewport;
        constexpr float size     = 28.f;
        if (!camera.valid || viewport.width < size || viewport.height < size)
            return markers;

        auto&       capture = world.getSingleton<EngineToolInputCaptureComponent>();
        const float width   = size / viewport.width;
        const float height  = size / viewport.height;
        world.forEachNonstructural<const WorldTransformComponent, const PointLightComponent>(
            [&](Entity entity, const WorldTransformComponent& transform, const PointLightComponent&)
            {
                if (!entitySelectable(world, entity) || isToolInternalEntity(world, entity) ||
                    world.hasComponent<rendering::HiddenVisualComponent>(entity))
                    return;
                const auto clip = camera.viewProjMatrix * transform.matrix[3];
                if (clip.w <= 0 || clip.z < 0 || clip.z > clip.w || std::abs(clip.x) > clip.w ||
                    std::abs(clip.y) > clip.w)
                    return;
                const auto position = glm::vec2(clip) * (0.5f / clip.w) + 0.5f;
                // Keep the pivot and translation axes clear.
                const float x       = std::clamp(position.x + 4.f / viewport.width, 0.f, 1.f - width);
                const float y       = std::clamp(position.y - height - 4.f / viewport.height, 0.f, 1.f - height);
                const bool  hovered = capture.pointerOverViewport && !capture.pointerOverToolUi &&
                                      capture.viewportPointerX >= x && capture.viewportPointerX < x + width &&
                                      capture.viewportPointerY >= y && capture.viewportPointerY < y + height;
                if (hovered)
                    capture.marker = entity;
                markers.push_back({{x, y, width, height}, debugdraw::Lights, entity == selected, hovered});
            });
        return markers;
    }
} // namespace gts::tools
