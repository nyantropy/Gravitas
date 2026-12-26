#include "ColliderComponent.h"

#include <stdexcept>
#include <variant>

#include "ECSWorld.h"
#include "GlmConfig.h"
#include "HierarchyComponent.h"
#include "PhysicsBodyComponent.h"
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

    void setStaticColliders(ECSWorld& world, Entity entity, Entity parent, const std::vector<ColliderShape>& shapes)
    {
        const bool hasBody = world.hasComponent<PhysicsBodyComponent>(entity);
        if (hasBody && world.getComponent<PhysicsBodyComponent>(entity).dynamic)
            throw std::invalid_argument("Cannot replace dynamic body colliders with static shapes");

        if (shapes.empty())
        {
            world.removeComponent<ColliderComponent>(entity);
            world.removeComponent<PhysicsBodyComponent>(entity);
            return;
        }

        // Initial placement can precede attachment. Validate before mutating an existing body.
        const auto placement = transform::resolvedWorldMatrix(world, parent) *
                               world.getComponent<TransformComponent>(entity).getModelMatrix();
        for (const auto& shape : shapes)
        {
            if (const auto* mesh = std::get_if<TriangleMesh>(&shape.geometry); mesh && !mesh->triangleCount())
                throw std::invalid_argument("Cannot install a mesh collider without geometry");
            shape.validatePlacement(placement);
        }

        const ColliderComponent colliders{shapes};
        if (!hasBody)
            world.addComponent(entity, PhysicsBodyComponent{.dynamic = false});
        world.addComponent(entity, colliders);
    }

    void validateColliderHierarchy(const ECSWorld& world, Entity root, Entity parent, const TransformComponent& local)
    {
        validateSubtree(world, root, transform::resolvedWorldMatrix(world, parent) * local.getModelMatrix());
    }
} // namespace gts::physics
