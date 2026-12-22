#include "TransformSceneFeature.h"

#include <algorithm>
#include <utility>

#include "ECSWorld.h"
#include "GtsScene.h"
#include "HierarchyComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformInvalidationLifecycle.h"
#include "TransformSystem.h"
#include "TransformWorldState.h"

namespace gts::transform
{
    void installTransformRuntime(ECSWorld& world, const EcsExecutionSelection& defaultSelection)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(defaultSelection);
        transformWorldState(world);
        world.registerAddCallback<TransformComponent>(
            [](ECSWorld& world, Entity entity, TransformComponent&)
            {
                markDirty(world, entity);
            });
        world.registerAddCallback<HierarchyComponent>(
            [](ECSWorld& world, Entity entity, HierarchyComponent&)
            {
                queueTransformDirty(world, entity);
            });
        // Removing a hierarchy component or destroying a parent promotes its
        // children to roots. Entity lifetime stays owned by application/gameplay
        // code; the transform module only repairs parent-child links.
        // Named attachments opt into parent-owned lifetime. Ordinary links still promote.
        world.registerRemoveCallback<HierarchyComponent>(
            [](ECSWorld& world, Entity entity, HierarchyComponent& hierarchy)
            {
                if (hierarchy.parent != INVALID_ENTITY && world.hasComponent<HierarchyComponent>(hierarchy.parent))
                {
                    auto& siblings = world.getComponent<HierarchyComponent>(hierarchy.parent).children;
                    std::erase(siblings, entity);
                }

                // Recursive removal can move this row, including when both entities
                // have the same components. Finish reading it before removing a child.
                const auto children = std::move(hierarchy.children);
                hierarchy.parent    = INVALID_ENTITY;
                queueTransformDirty(world, entity);
                for (Entity child : children)
                {
                    if (!world.hasComponent<HierarchyComponent>(child))
                        continue;

                    HierarchyComponent& childHierarchy = world.getComponent<HierarchyComponent>(child);
                    if (childHierarchy.parent != entity)
                        continue;
                    childHierarchy.parent = INVALID_ENTITY;
                    if (childHierarchy.ownedAttachmentName.empty())
                        queueTransformDirty(world, child);
                    else
                        world.destroyEntity(child);
                }
            });

        world.forEachSnapshot<TransformComponent>(
            [&world](Entity entity, TransformComponent&)
            {
                // Existing transforms can be present when low-level worlds install
                // the feature after creating entities.
                queueTransformDirty(world, entity);
            });
    }

    void installTransformResolver(ECSWorld&                    world,
                                  const EcsExecutionSelection& defaultSelection,
                                  EcsSystemGroup               resolverGroup)
    {
        if (!world.hasConfiguredDefaultExecutionSelection())
            world.configureDefaultExecutionSelection(defaultSelection);
        transformWorldState(world);
        world.addControllerSystem<TransformSystem>(resolverGroup);
    }

    void installTransformFeature(ECSWorld&                    world,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               resolverGroup)
    {
        installTransformRuntime(world, defaultSelection);
        installTransformResolver(world, defaultSelection, resolverGroup);
    }

    void installTransformRuntime(GtsScene& scene, const EcsExecutionSelection& defaultSelection)
    {
        if (!scene.markSceneFeatureInstalled("transform-runtime"))
            return;

        installTransformRuntime(scene.getWorld(), defaultSelection);
    }

    void installTransformResolver(GtsScene&                    scene,
                                  const EcsExecutionSelection& defaultSelection,
                                  EcsSystemGroup               resolverGroup)
    {
        if (!scene.markSceneFeatureInstalled("transform-resolver"))
            return;

        installTransformResolver(scene.getWorld(), defaultSelection, resolverGroup);
    }

    void installTransformFeature(GtsScene&                    scene,
                                 const EcsExecutionSelection& defaultSelection,
                                 EcsSystemGroup               resolverGroup)
    {
        installTransformRuntime(scene, defaultSelection);
        installTransformResolver(scene, defaultSelection, resolverGroup);
    }
} // namespace gts::transform
