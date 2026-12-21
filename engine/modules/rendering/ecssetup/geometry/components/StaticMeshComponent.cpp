#include "StaticMeshComponent.h"

#include "MeshBindingLifecycle.h"
#include "MeshGpuComponent.h"
#include "RenderingControllerContext.h"

namespace gts::rendering
{
    void preloadStaticMesh(const EcsControllerContext& ctx, const StaticMeshComponent& mesh)
    {
        auto* resources = controllerContext(ctx).resources;
        if (!resources)
            return;

        MeshGpuComponent binding;
        loadStaticMeshBinding(ctx.world, *resources, mesh, binding);
    }
}
