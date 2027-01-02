#include "FrustumCullingStrategy.h"
#include "FrustumCuller.h"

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
    const auto limits =
        snapshot.cameraUploads.empty() ? glm::vec2(-1.e30f, 1.e30f) : snapshot.cameraUploads.front().heightClip;
    if (cacheValid && cachedEnabled == enabled && cachedContentVersion == snapshot.contentVersion &&
        cachedFrustum == frustum && cachedHeightClip == limits)
        return;

    bool visibilityChanged = !cacheValid;
    for (RenderableSnapshot& renderable : snapshot.renderables)
    {
        const bool visible =
            !renderable.hasBounds ||
            (renderable.worldBounds.max.y >= limits.x && renderable.worldBounds.min.y <= limits.y &&
             (!enabled || FrustumCuller::isVisible(frustum, renderable.worldBounds.min, renderable.worldBounds.max)));
        if (renderable.visible != visible)
            visibilityChanged = true;
        renderable.visible = visible;
    }
    if (visibilityChanged)
        snapshot.visibilityVersion += 1;
    cachedHeightClip     = limits;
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

void FrustumCullingStrategy::setFrozen(bool newFrozen)
{
    if (frozen != newFrozen)
        cacheValid = false;
    frozen = newFrozen;
}

void FrustumCullingStrategy::resetCache()
{
    cacheValid         = false;
    frozenFrustumValid = false;
}
