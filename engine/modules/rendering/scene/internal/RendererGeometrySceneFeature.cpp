#include "RendererGeometrySceneFeature.h"
#include "SharedUnlitMaterialCache.h"
#include "MaterialRuntimeRegistry.h"

#include "RendererExecutionInputs.h"

#include "DynamicMeshBindingSystem.h"
#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "IResourceProvider.h"
#include "MaterialBindingSystem.h"
#include "MaterialReferenceComponent.h"
#include "MaterialReferenceHelpers.h"
#include "MaterialRuntime.h"
#include "MeshGpuComponent.h"
#include "QuadMeshBindingSystem.h"
#include "QuadMeshComponent.h"
#include "RenderDirtyComponent.h"
#include "RenderExtractionSnapshotBuilder.h"
#include "RenderGpuComponent.h"
#include "RenderGpuSystem.h"
#include "RenderObjectLifecycleSystem.h"
#include "RenderableCleanupSystem.h"
#include "StaticMeshBindingSystem.h"
#include "StaticMeshComponent.h"
#include "TextureAnimationComponent.h"
#include "TextureAnimationRuntimeComponent.h"
#include "TextureAnimationSystem.h"
#include "TransformInvalidationLifecycle.h"
#include "WorldTextBindingSystem.h"
#include "WorldTextComponent.h"
#include "WorldTextRuntimeComponent.h"
#include "WorldTransformComponent.h"

namespace gts::rendering
{
    void scheduleRenderTransformSyncFromWorldTransform(ECSWorld& world, Entity entity)
    {
        if (world.hasComponent<RenderGpuComponent>(entity) || hasRenderableDescriptor(world, entity))
            queueRenderTransformSync(world, entity);
    }

    void resetRendererGeometrySceneFeature(ECSWorld& world)
    {
        resetGeometryBindingLifecycleState(world);
        resetSharedUnlitMaterialCache(world);
        resetMaterialRuntime(world);
    }

    void installRendererGeometrySceneFeature(ECSWorld&                      world,
                                             IResourceProvider*             resources,
                                             const RendererExecutionInputs& execution)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(execution.defaultSelection);
        gts::transform::registerWorldTransformPublishedCallback(world, scheduleRenderTransformSyncFromWorldTransform);

        world.registerRemoveCallback<RenderGpuComponent>(
            [resources](ECSWorld& world, Entity entity, RenderGpuComponent& renderGpu)
            {
                RenderExtractionSnapshotBuilder::notifyRenderableRemoved(world, entity, renderGpu);

                if (renderGpu.objectSSBOSlot == RENDERABLE_SLOT_UNALLOCATED || resources == nullptr)
                    return;

                resources->releaseObjectSlot(renderGpu.objectSSBOSlot);
                renderGpu.objectSSBOSlot = RENDERABLE_SLOT_UNALLOCATED;
            });
        world.registerRemoveCallback<MeshGpuComponent>(
            [resources](ECSWorld& world, Entity entity, MeshGpuComponent& meshGpu)
            {
                queueRenderObjectRefresh(world, entity);

                if (!meshGpu.ownsProceduralMeshResource || meshGpu.meshID == 0 || resources == nullptr)
                    return;

                resources->releaseProceduralMesh(meshGpu.meshID);
                meshGpu.meshID                     = 0;
                meshGpu.ownsProceduralMeshResource = false;
            });
        world.registerAddCallback<StaticMeshComponent>(
            [](ECSWorld& world, Entity entity, StaticMeshComponent&)
            {
                queueStaticMeshRefresh(world, entity);
            });
        world.registerRemoveCallback<StaticMeshComponent>(
            [](ECSWorld& world, Entity entity, StaticMeshComponent&)
            {
                queueRenderableCleanup(world, entity);
            });
        world.registerAddCallback<QuadMeshComponent>(
            [](ECSWorld& world, Entity entity, QuadMeshComponent&)
            {
                queueQuadMeshRefresh(world, entity);
            });
        world.registerRemoveCallback<QuadMeshComponent>(
            [](ECSWorld& world, Entity entity, QuadMeshComponent&)
            {
                queueRenderableCleanup(world, entity);
            });
        world.registerAddCallback<DynamicMeshComponent>(
            [](ECSWorld& world, Entity entity, DynamicMeshComponent&)
            {
                queueDynamicMeshRefresh(world, entity);
            });
        world.registerRemoveCallback<DynamicMeshComponent>(
            [](ECSWorld& world, Entity entity, DynamicMeshComponent&)
            {
                queueRenderableCleanup(world, entity);
            });
        world.registerAddCallback<MaterialReferenceComponent>(
            [](ECSWorld& world, Entity entity, MaterialReferenceComponent& reference)
            {
                reference.material = registerMaterialUser(world, entity, reference.material);
                queueRenderObjectRefresh(world, entity);
            });
        world.registerRemoveCallback<MaterialReferenceComponent>(
            [](ECSWorld& world, Entity entity, MaterialReferenceComponent&)
            {
                unregisterMaterialUser(world, entity);
                queueRenderObjectRefresh(world, entity);
            });
        world.registerAddCallback<TextureAnimationComponent>(
            [](ECSWorld& world, Entity entity, TextureAnimationComponent&)
            {
                if (!world.hasComponent<TextureAnimationRuntimeComponent>(entity))
                    world.commands().addComponent<TextureAnimationRuntimeComponent>(entity,
                                                                                    TextureAnimationRuntimeComponent{});

                if (!world.hasComponent<RenderGpuComponent>(entity) ||
                    !world.hasComponent<RenderDirtyComponent>(entity))
                {
                    return;
                }

                auto& renderGpu       = world.getComponent<RenderGpuComponent>(entity);
                renderGpu.uvTransform = {1.0f, 1.0f, 0.0f, 0.0f};
                markObjectDataDirty(world, entity);
            });
        world.registerRemoveCallback<TextureAnimationComponent>(
            [](ECSWorld& world, Entity entity, TextureAnimationComponent&)
            {
                if (world.hasComponent<TextureAnimationRuntimeComponent>(entity))
                    world.commands().removeComponent<TextureAnimationRuntimeComponent>(entity);

                if (!world.hasComponent<RenderGpuComponent>(entity) ||
                    !world.hasComponent<RenderDirtyComponent>(entity))
                {
                    return;
                }

                auto& renderGpu       = world.getComponent<RenderGpuComponent>(entity);
                renderGpu.uvTransform = {1.0f, 1.0f, 0.0f, 0.0f};
                markObjectDataDirty(world, entity);
            });
        world.registerAddCallback<WorldTextComponent>(
            [](ECSWorld& world, Entity entity, WorldTextComponent&)
            {
                if (!world.hasComponent<WorldTextRuntimeComponent>(entity))
                    world.commands().addComponent<WorldTextRuntimeComponent>(entity, WorldTextRuntimeComponent{});
                queueMaterialRefresh(world, entity);
                queueRenderObjectRefresh(world, entity);
            });
        world.registerRemoveCallback<WorldTextComponent>(
            [](ECSWorld& world, Entity entity, WorldTextComponent&)
            {
                if (world.hasComponent<WorldTextRuntimeComponent>(entity))
                {
                    WorldTextRuntimeComponent& runtime = world.getComponent<WorldTextRuntimeComponent>(entity);
                    if (runtime.materialInitialized)
                    {
                        MaterialInstanceHandle material = runtime.material;
                        unregisterMaterialUser(world, entity);
                        materialRuntime(world).destroyInstance(material);
                        if (world.hasComponent<MaterialReferenceComponent>(entity) &&
                            world.getComponent<MaterialReferenceComponent>(entity).material == material)
                        {
                            world.commands().removeComponent<MaterialReferenceComponent>(entity);
                        }
                    }
                }

                if (world.hasComponent<WorldTextRuntimeComponent>(entity))
                    world.commands().removeComponent<WorldTextRuntimeComponent>(entity);

                queueRenderableCleanup(world, entity);
            });
        world.registerAddCallback<MeshGpuComponent>(
            [](ECSWorld& world, Entity entity, MeshGpuComponent&)
            {
                queueRenderObjectRefresh(world, entity);
                queueRenderTransformSync(world, entity);
            });
        world.registerAddCallback<WorldTransformComponent>(
            [](ECSWorld& world, Entity entity, WorldTransformComponent&)
            {
                queueRenderObjectRefresh(world, entity);
                scheduleRenderTransformSyncFromWorldTransform(world, entity);
            });

        world.addControllerSystem<StaticMeshBindingSystem>(execution.preparation);
        world.addControllerSystem<QuadMeshBindingSystem>(execution.preparation);
        world.addControllerSystem<DynamicMeshBindingSystem>(execution.preparation);
        world.addControllerSystem<WorldTextBindingSystem>(execution.preparation);
        world.addControllerSystem<MaterialBindingSystem>(execution.preparation);
        world.addControllerSystem<RenderObjectLifecycleSystem>(execution.preparation);
        world.addControllerSystem<RenderableCleanupSystem>(execution.preparation);
        world.addControllerSystem<RenderGpuSystem>(execution.preparation);
        world.addControllerSystem<TextureAnimationSystem>(execution.textureAnimation);

        world.forEachSnapshot<MaterialReferenceComponent>(
            [&world](Entity entity, MaterialReferenceComponent& reference)
            {
                reference.material = registerMaterialUser(world, entity, reference.material);
                queueRenderObjectRefresh(world, entity);
            });
        world.forEachSnapshot<RenderGpuComponent>(
            [&world](Entity entity, RenderGpuComponent&)
            {
                queueRenderTransformSync(world, entity);
            });
        world.forEachSnapshot<TextureAnimationComponent>(
            [&world](Entity entity, TextureAnimationComponent&)
            {
                if (!world.hasComponent<TextureAnimationRuntimeComponent>(entity))
                    world.commands().addComponent<TextureAnimationRuntimeComponent>(entity,
                                                                                    TextureAnimationRuntimeComponent{});
            });
        world.forEachSnapshot<WorldTextComponent>(
            [&world](Entity entity, WorldTextComponent&)
            {
                if (!world.hasComponent<WorldTextRuntimeComponent>(entity))
                    world.commands().addComponent<WorldTextRuntimeComponent>(entity, WorldTextRuntimeComponent{});
                queueMaterialRefresh(world, entity);
            });
    }
} // namespace gts::rendering
