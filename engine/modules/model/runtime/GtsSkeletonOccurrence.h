#pragma once

#include <memory>
#include <span>
#include <vector>
#include "GtsModelClipReference.h"
#include "GtsAnimationPlayback.h"

struct GtsModelBindingPalette;

// Exclusively owned by a model instance. Immutable skeleton/clip definitions stay resource-owned.
class GtsSkeletonOccurrence
{
    public:
    GtsSkeletonOccurrence();
    ~GtsSkeletonOccurrence();
    GtsSkeletonOccurrence(const GtsSkeletonOccurrence&);
    GtsSkeletonOccurrence& operator=(const GtsSkeletonOccurrence&);
    GtsSkeletonOccurrence(GtsSkeletonOccurrence&&) noexcept;
    GtsSkeletonOccurrence& operator=(GtsSkeletonOccurrence&&) noexcept;

    uint32_t                                    skeletonUseIndex() const;
    const GtsSkeletonAsset&                     skeleton() const;
    const GtsSkeletonPose&                      pose() const;
    const GtsAnimationPlayback&                 playback() const;
    const std::optional<GtsModelClipReference>& activeClip() const;

    private:
    friend class GtsModelInstance;
    uint32_t                useIndex   = 0;
    const GtsSkeletonAsset* definition = nullptr; // Borrowed from definitions retained by the parent instance.
    GtsAnimationPlayback    state; // Its pose is initialized even without an active clip; no second pose copy.
    std::optional<GtsModelClipReference> clip;
    std::vector<GtsModelBindingPalette>  bindingPalettes;
};

// Stable identity across updates. Does not keep either the instance or mutable pose alive.
// get() and the returned view are main-thread only; do not retain the raw view past owner destruction.
class GtsSkeletonOccurrenceReference
{
    public:
    const GtsSkeletonOccurrence* get() const;

    private:
    friend class GtsModelInstance;
    std::weak_ptr<const int>     lifetime;
    const GtsSkeletonOccurrence* occurrence = nullptr;
};
