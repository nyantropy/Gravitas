#include "CameraGpuSystem.h"

#include "GlmConfig.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "RenderCameraSelectionComponent.h"
#include "RenderingControllerContext.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

#include "ECSWorld.h"

void CameraGpuSystem::update(const EcsControllerContext& ctx)
{
    const auto preferred = ctx.world.hasAny<RenderCameraSelectionComponent>()
                               ? ctx.world.getSingleton<RenderCameraSelectionComponent>().preferredCamera
                               : INVALID_ENTITY;
    const float viewportAspect = gts::rendering::controllerContext(ctx).sceneViewportAspectRatio;
    ctx.world.forEach<CameraDescriptionComponent, CameraGpuComponent>(
        [&](Entity e, CameraDescriptionComponent& desc, CameraGpuComponent& gpu)
        {
            if (desc.matchViewportAspect)
                desc.aspectRatio = viewportAspect;

            // custom camera systems own this entity — do not overwrite their matrices
            // Rendering now finalizes the preferred view late. Initialize newly bound cameras here.
            if (e == preferred && gpu.active)
                return;

            const glm::vec3 position =
                ctx.world.hasComponent<WorldTransformComponent>(e)
                    ? gts::transform::worldPositionFromMatrix(ctx.world.getComponent<WorldTransformComponent>(e).matrix)
                    : glm::vec3(0.0f);

            sync(desc, position, gpu);
        });
}

void CameraGpuSystem::sync(const CameraDescriptionComponent& desc, const glm::vec3& position, CameraGpuComponent& gpu)
{
    gpu.worldPosition = position;
    gpu.viewMatrix    = glm::lookAt(position, desc.target, desc.up);
    gpu.projMatrix    = glm::perspective(desc.fov, desc.aspectRatio, desc.nearClip, desc.farClip);
    gpu.projMatrix[1][1] *= -1; // renderer clip-space Y-flip
    gpu.active = desc.active;
    gpu.dirty  = true;
}
