#include "FrustumCullingStrategy.h"

FrustumCullingStrategy::FrustumCullingStrategy(bool enabled) : enabled(enabled) {}

void FrustumCullingStrategy::filter(RenderExtractionSnapshot& snapshot)
{
    if (!frozen || !frozenFrustumValid)
    {
        frozenFrustum      = snapshot.frustum;
        frozenFrustumValid = true;
    }
    const FrustumPlanes& frustum = frozen ? frozenFrustum : snapshot.frustum;
    snapshot.cullingFrustum      = enabled ? std::optional{frustum} : std::nullopt;
    if (cacheValid && cachedEnabled == enabled && cachedContentVersion == snapshot.contentVersion &&
        cachedFrustum == frustum)
        return;

    bool visibilityChanged = !cacheValid;
    for (RenderableSnapshot& renderable : snapshot.renderables)
    {
        const bool visible = !enabled || !renderable.hasBounds ||
                             FrustumCuller::isVisible(frustum, renderable.worldBounds.min, renderable.worldBounds.max);
        if (renderable.visible != visible)
            visibilityChanged = true;
        renderable.visible = visible;
    }
    if (visibilityChanged)
        snapshot.visibilityVersion += 1;
    cachedFrustum        = frustum;
    cachedContentVersion = snapshot.contentVersion;
    cachedEnabled        = enabled;
    cacheValid           = true;
}

void FrustumCullingStrategy::setEnabled(bool newEnabled)
{
    if (enabled != newEnabled)
        cacheValid = false;
    enabled = newEnabled;
}

void FrustumCullingStrategy::toggleFreeze()
{
    frozen     = !frozen;
    cacheValid = false;
}

bool FrustumCullingStrategy::isFrozen() const
{
    return frozen;
}

void FrustumCullingStrategy::resetCache()
{
    cacheValid         = false;
    frozenFrustumValid = false;
}
