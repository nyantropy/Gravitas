#include "RendererSceneFeature.h"

#include "RenderingControllerContext.h"
#include "EcsControllerContext.h"
#include "GtsScene.h"
#include "RendererCameraSceneFeature.h"
#include "RendererGeometrySceneFeature.h"
#include "RendererParticleSceneFeature.h"
#include "TransformSceneFeature.h"

namespace gts::rendering
{
    void
    installRendererFeature(GtsScene& scene, const EcsControllerContext& ctx, const RendererExecutionInputs& execution)
    {
        gts::transform::installTransformFeature(scene, execution.defaultSelection, execution.preparation);

        if (!scene.markSceneFeatureInstalled("renderer"))
            return;

        ECSWorld&                world     = scene.getWorld();
        IResourceProvider* const resources = controllerContext(ctx).resources;
        installRendererGeometrySceneFeature(world, resources, execution);
        installRendererCameraSceneFeature(world, resources, execution);
        installRendererParticleSceneFeature(world, execution);
    }

} // namespace gts::rendering
