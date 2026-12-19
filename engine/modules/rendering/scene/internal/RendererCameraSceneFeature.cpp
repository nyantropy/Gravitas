#include "RendererCameraSceneFeature.h"

#include "RendererExecutionInputs.h"

#include "ActiveCameraViewSystem.h"
#include "CameraBindingLifecycle.h"
#include "CameraBindingSystem.h"
#include "CameraDescriptionComponent.h"
#include "CameraGpuComponent.h"
#include "CameraGpuSystem.h"
#include "CameraLifecycleSystem.h"
#include "DefaultCameraControlSystem.h"
#include "ECSWorld.h"
#include "IResourceProvider.h"

namespace gts::rendering
{
    void resetRendererCameraSceneFeature(ECSWorld& world)
    {
        resetCameraBindingLifecycleState(world);
    }

    void installRendererCameraSceneFeature(ECSWorld&                      world,
                                           IResourceProvider*             resources,
                                           const RendererExecutionInputs& execution)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(execution.defaultSelection);
        world.registerRemoveCallback<CameraGpuComponent>(
            [resources](ECSWorld&, Entity, CameraGpuComponent& cameraGpu)
            {
                if (cameraGpu.viewID == 0 || resources == nullptr)
                    return;

                resources->releaseCameraBuffer(cameraGpu.viewID);
                cameraGpu.viewID = 0;
            });
        world.registerAddCallback<CameraDescriptionComponent>(
            [](ECSWorld& world, Entity entity, CameraDescriptionComponent&)
            {
                queueCameraRefresh(world, entity);
            });
        world.registerRemoveCallback<CameraDescriptionComponent>(
            [](ECSWorld& world, Entity entity, CameraDescriptionComponent&)
            {
                queueCameraCleanup(world, entity);
            });

        world.addControllerSystem<CameraLifecycleSystem>(execution.camera);
        world.addControllerSystem<DefaultCameraControlSystem>(execution.camera);
        world.addControllerSystem<CameraGpuSystem>(execution.camera);
        world.addControllerSystem<CameraBindingSystem>(execution.camera);
        world.addControllerSystem<ActiveCameraViewSystem>(execution.camera);

        world.forEachSnapshot<CameraDescriptionComponent>(
            [&world](Entity entity, CameraDescriptionComponent&)
            {
                queueCameraRefresh(world, entity);
            });
    }
} // namespace gts::rendering
