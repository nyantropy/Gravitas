#pragma once

#include "RenderExtractionSnapshot.h"

class IVisibilityStrategy
{
    public:
    virtual ~IVisibilityStrategy();

    virtual void filter(RenderExtractionSnapshot& snapshot) = 0;

    virtual void setEnabled(bool enabled);

    virtual bool isEnabled() const;

    virtual void toggleFreeze();

    virtual bool isFrozen() const;

    virtual void resetCache();
};
