#include "CameraBindingSystem.h"

#include "RenderingControllerContext.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "IResourceProvider.h"

#include "ECSWorld.h"

void CameraBindingSystem::update(const EcsControllerContext& ctx)
{
    ctx.world.forEach<CameraDescriptionComponent, CameraGpuComponent>(
        [&](Entity e, CameraDescriptionComponent&, CameraGpuComponent& gpu)
        {
            if (gpu.viewID == 0)
                gpu.viewID = gts::rendering::controllerContext(ctx).resources->requestCameraBuffer();

            // Matrix uploads are performed by the renderer after the
            // current frame's fence has been waited. Clearing this keeps
            // the component's "CPU matrix changed" flag from accumulating.
            gpu.dirty = false;
        });
}
