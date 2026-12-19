#include "CameraGpuSystem.h"

#include "GlmConfig.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "CameraOverrideComponent.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

#include "ECSWorld.h"

void CameraGpuSystem::update(const EcsControllerContext& ctx)
{
    ctx.world.forEach<CameraDescriptionComponent, CameraGpuComponent>(
        [&](Entity e, CameraDescriptionComponent& desc, CameraGpuComponent& gpu)
        {
            // custom camera systems own this entity — do not overwrite their matrices
            if (ctx.world.hasComponent<CameraOverrideComponent>(e))
                return;

            const glm::vec3 position =
                ctx.world.hasComponent<WorldTransformComponent>(e)
                    ? gts::transform::worldPositionFromMatrix(ctx.world.getComponent<WorldTransformComponent>(e).matrix)
                    : glm::vec3(0.0f);

            gpu.viewMatrix = glm::lookAt(position, desc.target, desc.up);

            gpu.projMatrix = glm::perspective(desc.fov, desc.aspectRatio, desc.nearClip, desc.farClip);
            gpu.projMatrix[1][1] *= -1; // renderer clip-space Y-flip

            gpu.active = desc.active;
            gpu.dirty  = true;
        });
}
