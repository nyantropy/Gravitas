#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "Entity.h"
#include "GlmConfig.h"

class ECSWorld;

namespace gts::transform
{
    enum class ReparentTransformPolicy
    {
        PreserveLocal,
        PreserveWorld
    };

    glm::mat4 resolvedWorldMatrix(const ECSWorld& world, Entity entity);

    void detachFromParent(ECSWorld& world, Entity child);

    bool attachToParent(ECSWorld& world, Entity child, Entity parent, ReparentTransformPolicy policy);

    // Default reparenting preserves local transform values. If the parent has a
    // non-identity world transform, the child will move in world space.
    bool attachToParent(ECSWorld& world, Entity child, Entity parent);

    bool attachToParentPreserveWorld(ECSWorld& world, Entity child, Entity parent);

    // An owned child is a named attachment point in its parent's local space.
    // Detaching or reparenting releases the previous ownership.
    void        attachOwnedChild(ECSWorld& world, Entity child, Entity parent, std::string name);
    Entity      findAttachment(const ECSWorld& world, Entity parent, std::string_view name);
    std::size_t countOwnedEntities(const ECSWorld& world, std::span<const Entity> roots);

} // namespace gts::transform
