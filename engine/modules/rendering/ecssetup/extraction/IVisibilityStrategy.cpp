#include "IVisibilityStrategy.h"

void IVisibilityStrategy::setEnabled(bool enabled)
{
    (void)enabled;
}

void IVisibilityStrategy::toggleFreeze() {}

bool IVisibilityStrategy::isFrozen() const
{
    return false;
}

void IVisibilityStrategy::resetCache() {}

IVisibilityStrategy::~IVisibilityStrategy() = default;
