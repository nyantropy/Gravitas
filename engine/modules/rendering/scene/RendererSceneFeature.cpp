#include "RendererSceneFeature.h"

#include "DefaultCameraControlSystem.h"
#include "RendererWorldInstaller.h"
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
        if (!scene.markSceneFeatureInstalled("renderer"))
            return;

        ECSWorld& world = scene.getWorld();
        world.addControllerSystem<DefaultCameraControlSystem>(execution.camera);
        gts::transform::installTransformFeature(scene, execution.defaultSelection, execution.preparation);

        const auto*                  installer = ctx.frameData.get<const RendererWorldInstaller*>();
        const RendererWorldInstaller cpuOnly{};
        (installer ? *installer : cpuOnly).install(world, execution);
        installRendererParticleSceneFeature(world, execution);
    }

    void RendererWorldInstaller::install(ECSWorld& world, const RendererExecutionInputs& execution) const
    {
        installRendererGeometrySceneFeature(world, resources, execution);
        installRendererCameraSceneFeature(world, resources, execution);
    }

} // namespace gts::rendering
