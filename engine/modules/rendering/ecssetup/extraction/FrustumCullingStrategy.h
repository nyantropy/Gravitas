#pragma once

#include <cstddef>

#include "FrustumCuller.h"
#include "IVisibilityStrategy.h"

class FrustumCullingStrategy : public IVisibilityStrategy
{
    public:
    explicit FrustumCullingStrategy(bool enabled = true);

    void filter(RenderExtractionSnapshot& snapshot) override;

    void setEnabled(bool newEnabled) override;

    bool isEnabled() const override;

    void toggleFreeze() override;

    bool isFrozen() const override;

    void resetCache() override;

    private:
    bool          enabled = true;
    bool          frozen  = false;
    FrustumPlanes frozenFrustum{};
    bool          frozenFrustumValid = false;
    FrustumPlanes cachedFrustum{};
    uint64_t      cachedContentVersion = 0;
    bool          cachedEnabled        = true;
    bool          cacheValid           = false;
};
