#pragma once

#include <cstdint>

#include "RenderExtractionSnapshot.h"

class FrustumCullingStrategy
{
    public:
    explicit FrustumCullingStrategy(bool enabled = true);

    void filter(RenderExtractionSnapshot& snapshot);

    void setEnabled(bool newEnabled);

    void setFrozen(bool frozen);

    void resetCache();

    private:
    bool          enabled = true;
    bool          frozen  = false;
    FrustumPlanes frozenFrustum{};
    bool          frozenFrustumValid = false;
    glm::vec2     cachedHeightClip{};
    FrustumPlanes cachedFrustum{};
    uint64_t      cachedContentVersion = 0;
    bool          cachedEnabled        = true;
    bool          cacheValid           = false;
};
