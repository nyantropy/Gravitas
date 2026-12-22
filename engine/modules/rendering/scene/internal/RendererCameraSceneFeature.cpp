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
#include "RenderCameraSelectionComponent.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"

namespace gts::rendering
{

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

    void finalizeCameraView(ECSWorld& world, Entity preferredCamera)
    {
        auto& selection           = world.hasAny<RenderCameraSelectionComponent>()
                                        ? world.getSingleton<RenderCameraSelectionComponent>()
                                        : world.createSingleton<RenderCameraSelectionComponent>();
        selection.preferredCamera = preferredCamera;

        // Late writers run after transform resolution. Use the authored pose for this frame.
        const auto refresh = [&](Entity entity, const CameraDescriptionComponent& desc, CameraGpuComponent& gpu)
        {
            const auto pose = gts::transform::resolvedWorldMatrix(world, entity);
            CameraGpuSystem::sync(desc, gts::transform::worldPositionFromMatrix(pose), gpu);
        };
        if (preferredCamera == INVALID_ENTITY)
        {
            // Both the retiring and returning cameras can have new active flags.
            world.forEach<CameraDescriptionComponent, CameraGpuComponent>(refresh);
        }
        else if (world.hasComponent<CameraGpuComponent>(preferredCamera))
        {
            refresh(preferredCamera,
                    world.getComponent<CameraDescriptionComponent>(preferredCamera),
                    world.getComponent<CameraGpuComponent>(preferredCamera));
        }
        ActiveCameraViewSystem::publish(world);
    }

    std::optional<glm::mat4> cameraViewProjection(const ECSWorld& world, Entity camera)
    {
        if (!world.hasComponent<CameraGpuComponent>(camera))
            return std::nullopt;
        const auto& view = world.getComponent<CameraGpuComponent>(camera);
        return view.projMatrix * view.viewMatrix;
    }
} // namespace gts::rendering
