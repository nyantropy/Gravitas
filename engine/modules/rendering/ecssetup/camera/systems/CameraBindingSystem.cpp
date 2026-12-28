#include "CameraBindingSystem.h"

#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "IResourceProvider.h"

#include "ECSWorld.h"

CameraBindingSystem::CameraBindingSystem(IResourceProvider& provider) : resources(provider) {}

void CameraBindingSystem::update(const EcsControllerContext& ctx)
{
    ctx.world.forEach<CameraDescriptionComponent, CameraGpuComponent>(
        [&](Entity, CameraDescriptionComponent&, CameraGpuComponent& gpu)
        {
            if (gpu.viewID == 0)
                gpu.viewID = resources.requestCameraBuffer();

            // Matrix uploads are performed by the renderer after the
            // current frame's fence has been waited. Clearing this keeps
            // the component's "CPU matrix changed" flag from accumulating.
            // The renderer no longer consumes a CPU dirty flag.
        });
}
