#include "CameraGpuSystem.h"

#include "GlmConfig.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "RenderingControllerContext.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

#include "ECSWorld.h"

void CameraGpuSystem::update(const EcsControllerContext& ctx)
{
    const float viewportAspect = gts::rendering::controllerContext(ctx).sceneViewport.aspect();
    ctx.world.forEach<CameraDescriptionComponent, CameraGpuComponent>(
        [&](Entity e, CameraDescriptionComponent& desc, CameraGpuComponent& gpu)
        {
            if (desc.matchViewportAspect)
                desc.aspectRatio = viewportAspect;

            // custom camera systems own this entity — do not overwrite their matrices
            // Rendering now finalizes the preferred view late. Initialize newly bound cameras here.
            // Tool cameras now use this same pass after authoring their pose.

            const glm::vec3 position =
                ctx.world.hasComponent<WorldTransformComponent>(e)
                    ? gts::transform::worldPositionFromMatrix(ctx.world.getComponent<WorldTransformComponent>(e).matrix)
                    : glm::vec3(0.0f);

            gpu.worldPosition = position;
            gpu.viewMatrix    = glm::lookAt(position, desc.target, desc.up);
            gpu.projMatrix    = glm::perspective(desc.fov, desc.aspectRatio, desc.nearClip, desc.farClip);
            gpu.projMatrix[1][1] *= -1; // renderer clip-space Y-flip
            gpu.active = desc.active;
            gpu.dirty  = true;
        });
}
