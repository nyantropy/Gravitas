#include "IVisibilityStrategy.h"

void IVisibilityStrategy::setEnabled(bool enabled)
{
    (void)enabled;
}

bool IVisibilityStrategy::isEnabled() const
{
    return true;
}

void IVisibilityStrategy::toggleFreeze() {}

bool IVisibilityStrategy::isFrozen() const
{
    return false;
}

void IVisibilityStrategy::resetCache() {}

IVisibilityStrategy::~IVisibilityStrategy() = default;
