#include "ActiveCameraViewSystem.h"

#include "ActiveCameraViewStateComponent.h"
#include "CameraGpuComponent.h"
#include "RenderCameraSelectionComponent.h"

#include "ECSWorld.h"

void ActiveCameraViewSystem::update(const EcsControllerContext& ctx)
{
    publish(ctx.world);
}

void ActiveCameraViewSystem::publish(ECSWorld& world)
{
    auto& state       = world.hasAny<ActiveCameraViewStateComponent>()
                            ? world.getSingleton<ActiveCameraViewStateComponent>()
                            : world.createSingleton<ActiveCameraViewStateComponent>();
    state             = {};
    const auto select = [&](Entity entity, const CameraGpuComponent& camera)
    {
        if (state.valid || !camera.active || camera.viewID == 0)
            return;
        state.activeCamera   = entity;
        state.viewMatrix     = camera.viewMatrix;
        state.projMatrix     = camera.projMatrix;
        state.viewProjMatrix = camera.projMatrix * camera.viewMatrix;
        state.valid          = true;
    };
    if (world.hasAny<RenderCameraSelectionComponent>())
    {
        const auto preferred = world.getSingleton<RenderCameraSelectionComponent>().preferredCamera;
        if (world.hasComponent<CameraGpuComponent>(preferred))
            select(preferred, world.getComponent<CameraGpuComponent>(preferred));
    }
    if (!state.valid)
        world.forEach<CameraGpuComponent>(select);
}

const CameraGpuComponent* ActiveCameraViewSystem::activeCamera(const ECSWorld& world)
{
    if (!world.hasAny<ActiveCameraViewStateComponent>())
        return nullptr;
    const auto& view = world.getSingleton<ActiveCameraViewStateComponent>();
    if (!view.valid || !world.hasComponent<CameraGpuComponent>(view.activeCamera))
        return nullptr;
    return &world.getComponent<CameraGpuComponent>(view.activeCamera);
}
