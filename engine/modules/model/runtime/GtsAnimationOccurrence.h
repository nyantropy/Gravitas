#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>
#include "GtsModelClipReference.h"
#include "GtsAnimationPlayback.h"

struct GtsModelBindingPalette;

// Exclusively owned by a model instance. Immutable skeleton/clip definitions stay resource-owned.
class GtsAnimationOccurrence
{
    public:
    GtsAnimationOccurrence();
    ~GtsAnimationOccurrence();
    GtsAnimationOccurrence(const GtsAnimationOccurrence&);
    GtsAnimationOccurrence& operator=(const GtsAnimationOccurrence&);
    GtsAnimationOccurrence(GtsAnimationOccurrence&&) noexcept;
    GtsAnimationOccurrence& operator=(GtsAnimationOccurrence&&) noexcept;

    uint32_t                                    hierarchyUseIndex() const;
    uint64_t                                    seekRevision() const;
    uint64_t                                    cutRevision() const;
    const GtsAnimationHierarchy&                hierarchy() const;
    const GtsAnimationPose&                     pose() const;
    const GtsAnimationPlayback&                 playback() const;
    const std::optional<GtsModelClipReference>& activeClip() const;

    private:
    friend class GtsModelInstance;
    uint32_t                     useIndex    = 0;
    uint64_t                     seekVersion = 0;
    uint64_t                     cutVersion  = 0;
    struct Blend
    {
        GtsAnimationPose source;
        double           duration;
        double           elapsed = 0;
    };
    std::optional<Blend>         blend;
    const GtsAnimationHierarchy* definition  = nullptr; // Borrowed from definitions retained by the parent instance.
    GtsAnimationPlayback         state; // Its pose is initialized even without an active clip; no second pose copy.
    std::optional<GtsModelClipReference>   clip;
    std::optional<GtsAnimationClipBinding> clipBinding;
    std::vector<GtsModelBindingPalette>    bindingPalettes;
};

// Stable identity across updates. Does not keep either the instance or mutable pose alive.
// get() and the returned view are main-thread only; do not retain the raw view past owner destruction.
class GtsAnimationOccurrenceReference
{
    public:
    const GtsAnimationOccurrence* get() const;

    private:
    friend class GtsModelInstance;
    std::weak_ptr<const int>      lifetime;
    const GtsAnimationOccurrence* occurrence = nullptr;
};
