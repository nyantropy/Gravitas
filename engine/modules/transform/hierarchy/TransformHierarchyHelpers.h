#pragma once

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

} // namespace gts::transform
