#include "ActiveCameraViewSystem.h"

#include <limits>
#include "ActiveCameraViewStateComponent.h"
#include "CameraGpuComponent.h"
#include "RenderCameraSelectionComponent.h"

#include "ECSWorld.h"

void ActiveCameraViewSystem::update(const EcsControllerContext& ctx)
{
    ActiveCameraViewStateComponent& state = ctx.world.hasAny<ActiveCameraViewStateComponent>()
                                                ? ctx.world.getSingleton<ActiveCameraViewStateComponent>()
                                                : ctx.world.createSingleton<ActiveCameraViewStateComponent>();

    state.activeCamera   = Entity{std::numeric_limits<EntityId>::max()};
    state.viewMatrix     = glm::mat4(1.0f);
    state.projMatrix     = glm::mat4(1.0f);
    state.viewProjMatrix = glm::mat4(1.0f);
    state.valid          = false;

    if (ctx.world.hasAny<RenderCameraSelectionComponent>())
    {
        const Entity preferred = ctx.world.getSingleton<RenderCameraSelectionComponent>().preferredCamera;
        if (preferred.id != std::numeric_limits<EntityId>::max() &&
            ctx.world.hasComponent<CameraGpuComponent>(preferred))
        {
            const CameraGpuComponent& camera = ctx.world.getComponent<CameraGpuComponent>(preferred);
            if (camera.active)
            {
                state.activeCamera   = preferred;
                state.viewMatrix     = camera.viewMatrix;
                state.projMatrix     = camera.projMatrix;
                state.viewProjMatrix = camera.projMatrix * camera.viewMatrix;
                state.valid          = true;
                return;
            }
        }
    }

    ctx.world.forEach<CameraGpuComponent>(
        [&](Entity entity, CameraGpuComponent& camera)
        {
            if (state.valid || !camera.active)
                return;

            state.activeCamera   = entity;
            state.viewMatrix     = camera.viewMatrix;
            state.projMatrix     = camera.projMatrix;
            state.viewProjMatrix = camera.projMatrix * camera.viewMatrix;
            state.valid          = true;
        });
}
