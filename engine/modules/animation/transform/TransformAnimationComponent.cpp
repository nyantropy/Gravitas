#include "TransformAnimationComponent.h"

bool TransformAnimationComponent::hasMode(TransformAnimationMode mode) const
{
    return (activeModes & static_cast<uint32_t>(mode)) != 0;
}

void TransformAnimationComponent::enableMode(TransformAnimationMode mode)
{
    activeModes |= static_cast<uint32_t>(mode);
}

void TransformAnimationComponent::disableMode(TransformAnimationMode mode)
{
    activeModes &= ~static_cast<uint32_t>(mode);
}
