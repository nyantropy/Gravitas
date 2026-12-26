#include "ColliderComponent.h"

#include "ECSWorld.h"
#include "GlmConfig.h"
#include "HierarchyComponent.h"
#include "TransformComponent.h"
#include "TransformHierarchyHelpers.h"

namespace gts::physics
{
    namespace
    {
        void validateSubtree(const ECSWorld& world, Entity entity, const glm::mat4& placement)
        {
            if (world.hasComponent<ColliderComponent>(entity))
                for (const auto& shape : world.getComponent<ColliderComponent>(entity).shapes)
                    shape.validatePlacement(placement);

            if (!world.hasComponent<HierarchyComponent>(entity))
                return;
            for (const Entity child : world.getComponent<HierarchyComponent>(entity).children)
            {
                if (world.hasComponent<TransformComponent>(child))
                    validateSubtree(
                        world, child, placement * world.getComponent<TransformComponent>(child).getModelMatrix());
            }
        }
    } // namespace

    void validateColliderHierarchy(const ECSWorld& world, Entity root, Entity parent, const TransformComponent& local)
    {
        validateSubtree(world, root, transform::resolvedWorldMatrix(world, parent) * local.getModelMatrix());
    }
} // namespace gts::physics
