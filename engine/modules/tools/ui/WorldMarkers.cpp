#include "SliceRay.h"
#include "WorldMarkers.h"

#include <algorithm>
#include <cmath>
#include "ActiveCameraViewStateComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolSelectionHelpers.h"
#include "HiddenVisualComponent.h"
#include "ParticleEmitterComponent.h"
#include "ParticleEffectComponent.h"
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
        if ((!overlays[debugdraw::Lights] && !overlays[debugdraw::ParticleEffects]) ||
            !world.hasAny<ActiveCameraViewStateComponent>())
            return markers;
        const auto&     camera   = world.getSingleton<ActiveCameraViewStateComponent>();
        const auto&     viewport = rendering::controllerContext(ctx).sceneViewport;
        constexpr float size     = 28.f;
        if (!camera.valid || viewport.width < size || viewport.height < size)
            return markers;

        auto&       capture = world.getSingleton<EngineToolInputCaptureComponent>();
        const float width   = size / viewport.width;
        const float height  = size / viewport.height;
        const auto  project =
            [&](Entity entity, const WorldTransformComponent& transform, debugdraw::WorldOverlay category)
        {
            if (!entitySelectable(world, entity) || isToolInternalEntity(world, entity) ||
                world.hasComponent<rendering::HiddenVisualComponent>(entity))
                return;
            if (!insideSlice(world, transform.matrix[3].y))
                return;
            const auto clip = camera.viewProjMatrix * transform.matrix[3];
            if (clip.w <= 0 || clip.z < 0 || clip.z > clip.w || std::abs(clip.x) > clip.w || std::abs(clip.y) > clip.w)
                return;
            const auto position = glm::vec2(clip) * (0.5f / clip.w) + 0.5f;
            // Keep the pivot and translation axes clear.
            const float offset  = category == debugdraw::Lights ? 4.f : -12.f - size;
            const float x       = std::clamp(position.x + offset / viewport.width, 0.f, 1.f - width);
            const float y       = std::clamp(position.y - height - 4.f / viewport.height, 0.f, 1.f - height);
            const bool  hovered = capture.pointerOverViewport && !capture.pointerOverToolUi &&
                                  capture.viewportPointerX >= x && capture.viewportPointerX < x + width &&
                                  capture.viewportPointerY >= y && capture.viewportPointerY < y + height;
            if (hovered)
                capture.marker = entity;
            const bool active =
                isValidToolEntity(selected) && (entity == selected || selectionProxyTarget(world, entity) == selected);
            markers.push_back({{x, y, width, height}, category, active, hovered});
        };
        if (overlays[debugdraw::Lights])
            world.forEachNonstructural<const WorldTransformComponent, const PointLightComponent>(
                [&](Entity entity, const WorldTransformComponent& transform, const PointLightComponent&)
                {
                    project(entity, transform, debugdraw::Lights);
                });
        if (overlays[debugdraw::ParticleEffects])
        {
            world.forEachNonstructural<const WorldTransformComponent, const ParticleEffectComponent>(
                [&](Entity entity, const WorldTransformComponent& transform, const ParticleEffectComponent&)
                {
                    project(entity, transform, debugdraw::ParticleEffects);
                });
            world.forEachNonstructural<const WorldTransformComponent, const ParticleEmitterComponent>(
                [&](Entity entity, const WorldTransformComponent& transform, const ParticleEmitterComponent&)
                {
                    if (!world.hasComponent<ParticleEffectComponent>(entity))
                        project(entity, transform, debugdraw::ParticleEffects);
                });
        }
        return markers;
    }
} // namespace gts::tools
