#include "TransformHierarchyHelpers.h"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

#include "ECSWorld.h"
#include "HierarchyComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformMatrixHelpers.h"
#include "TransformWorldState.h"
#include "WorldTransformComponent.h"

namespace gts::transform
{
    namespace
    {
        HierarchyComponent& ensureHierarchy(ECSWorld& world, Entity entity)
        {
            if (!world.hasComponent<HierarchyComponent>(entity))
                world.addComponent(entity, HierarchyComponent{});
            return world.getComponent<HierarchyComponent>(entity);
        }

        bool hasAncestor(const ECSWorld& world, Entity entity, Entity ancestor)
        {
            if (entity == INVALID_ENTITY || ancestor == INVALID_ENTITY)
                return false;

            Entity current = entity;
            while (current != INVALID_ENTITY && world.hasComponent<HierarchyComponent>(current))
            {
                current = world.getComponent<HierarchyComponent>(current).parent;
                if (current.id == ancestor.id)
                    return true;
            }

            return false;
        }

        std::size_t countOwnedDescendants(const ECSWorld& world, Entity parent)
        {
            if (!world.hasComponent<HierarchyComponent>(parent))
                return 0;

            std::size_t count = 0;
            for (const Entity child : world.getComponent<HierarchyComponent>(parent).children)
            {
                if (!world.getComponent<HierarchyComponent>(child).ownedAttachmentName.empty())
                    count += 1 + countOwnedDescendants(world, child);
            }
            return count;
        }
    } // namespace

    glm::mat4 resolvedWorldMatrix(const ECSWorld& world, Entity entity)
    {
        if (entity == INVALID_ENTITY)
            return glm::mat4(1.0f);

        glm::mat4 matrix = glm::mat4(1.0f);
        if (world.hasComponent<TransformComponent>(entity))
            matrix = world.getComponent<TransformComponent>(entity).getModelMatrix();
        else if (world.hasComponent<WorldTransformComponent>(entity))
            matrix = world.getComponent<WorldTransformComponent>(entity).matrix;

        if (!world.hasComponent<HierarchyComponent>(entity))
            return matrix;

        const Entity parent = world.getComponent<HierarchyComponent>(entity).parent;
        if (parent == INVALID_ENTITY || parent.id == entity.id || hasAncestor(world, parent, entity))
            return matrix;

        return resolvedWorldMatrix(world, parent) * matrix;
    }

    void detachFromParent(ECSWorld& world, Entity child)
    {
        if (!world.hasComponent<HierarchyComponent>(child))
            return;

        HierarchyComponent& childHierarchy = world.getComponent<HierarchyComponent>(child);
        const Entity        parent         = childHierarchy.parent;
        if (parent != INVALID_ENTITY && world.hasComponent<HierarchyComponent>(parent))
        {
            auto& siblings = world.getComponent<HierarchyComponent>(parent).children;
            std::erase(siblings, child);
        }

        childHierarchy.parent = INVALID_ENTITY;
        childHierarchy.ownedAttachmentName.clear();
        queueTransformDirty(world, child);
    }

    bool attachToParent(ECSWorld& world, Entity child, Entity parent, ReparentTransformPolicy policy)
    {
        if (child == INVALID_ENTITY || child.id == parent.id)
            return false;

        if (parent != INVALID_ENTITY && hasAncestor(world, parent, child))
            return false;

        glm::mat4 previousWorldMatrix(1.0f);
        if (policy == ReparentTransformPolicy::PreserveWorld)
            previousWorldMatrix = resolvedWorldMatrix(world, child);

        detachFromParent(world, child);
        HierarchyComponent& childHierarchy = ensureHierarchy(world, child);
        childHierarchy.parent              = parent;

        if (parent != INVALID_ENTITY)
        {
            auto&      children = ensureHierarchy(world, parent).children;
            const auto it       = std::find(children.begin(), children.end(), child);
            if (it == children.end())
                children.push_back(child);
        }

        if (policy == ReparentTransformPolicy::PreserveWorld && world.hasComponent<TransformComponent>(child))
        {
            const glm::mat4     parentWorldMatrix = resolvedWorldMatrix(world, parent);
            const glm::mat4     localMatrix       = glm::inverse(parentWorldMatrix) * previousWorldMatrix;
            TransformComponent& transform         = world.getComponent<TransformComponent>(child);
            if (decomposeMatrixToTransform(localMatrix, transform))
                markDirty(world, child);
        }

        queueTransformDirty(world, child);
        return true;
    }

    bool attachToParent(ECSWorld& world, Entity child, Entity parent)
    {
        return attachToParent(world, child, parent, ReparentTransformPolicy::PreserveLocal);
    }

    bool attachToParentPreserveWorld(ECSWorld& world, Entity child, Entity parent)
    {
        return attachToParent(world, child, parent, ReparentTransformPolicy::PreserveWorld);
    }

    void attachOwnedChild(ECSWorld& world, Entity child, Entity parent, std::string name)
    {
        if (name.empty() || !world.hasComponent<TransformComponent>(parent) ||
            !world.hasComponent<TransformComponent>(child))
            throw std::invalid_argument("An attachment requires a name and two transformed entities");

        const Entity existing = findAttachment(world, parent, name);
        if (existing == child)
            return;
        if (existing != INVALID_ENTITY)
            throw std::invalid_argument("Duplicate attachment name: " + name);

        const bool sameParent = world.hasComponent<HierarchyComponent>(child) &&
                                world.getComponent<HierarchyComponent>(child).parent == parent;
        if (!sameParent && !attachToParent(world, child, parent))
            throw std::invalid_argument("Attachment would create a transform cycle: " + name);

        world.getComponent<HierarchyComponent>(child).ownedAttachmentName = std::move(name);
    }

    Entity findAttachment(const ECSWorld& world, Entity parent, std::string_view name)
    {
        if (name.empty() || !world.hasComponent<HierarchyComponent>(parent))
            return INVALID_ENTITY;

        for (const Entity child : world.getComponent<HierarchyComponent>(parent).children)
        {
            if (world.getComponent<HierarchyComponent>(child).ownedAttachmentName == name)
                return child;
        }
        return INVALID_ENTITY;
    }

    std::size_t countOwnedEntities(const ECSWorld& world, std::span<const Entity> roots)
    {
        std::size_t count = roots.size();
        for (const Entity root : roots)
            count += countOwnedDescendants(world, root);
        return count;
    }

} // namespace gts::transform
