#include "StaticMeshComponent.h"

#include <utility>
#include "MeshBindingLifecycle.h"
#include "MeshGpuComponent.h"
#include "RenderingControllerContext.h"

namespace gts::rendering
{
    std::vector<MaterialInstanceHandle> preloadStaticMesh(const EcsControllerContext& ctx, const StaticMeshComponent& mesh)
    {
        auto* resources = controllerContext(ctx).resources;
        if (!resources)
            return {};

        MeshGpuComponent binding;
        loadStaticMeshBinding(ctx.world, *resources, mesh, binding);
        return std::move(binding.submeshMaterials);
    }
}
