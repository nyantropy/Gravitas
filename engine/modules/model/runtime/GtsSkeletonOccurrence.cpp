#include "GtsSkeletonOccurrence.h"
#include "GtsModelBindingPalette.h"

uint32_t GtsSkeletonOccurrence::skeletonUseIndex() const
{
    return useIndex;
}

const GtsSkeletonAsset& GtsSkeletonOccurrence::skeleton() const
{
    return *definition;
}

const GtsSkeletonPose& GtsSkeletonOccurrence::pose() const
{
    return *state.pose;
}

const GtsAnimationPlayback& GtsSkeletonOccurrence::playback() const
{
    return state;
}

const std::optional<GtsModelClipReference>& GtsSkeletonOccurrence::activeClip() const
{
    return clip;
}

const GtsSkeletonOccurrence* GtsSkeletonOccurrenceReference::get() const
{
    return lifetime.expired() ? nullptr : occurrence;
}

GtsSkeletonOccurrence::GtsSkeletonOccurrence()                                            = default;
GtsSkeletonOccurrence::~GtsSkeletonOccurrence()                                           = default;
GtsSkeletonOccurrence::GtsSkeletonOccurrence(const GtsSkeletonOccurrence&)                = default;
GtsSkeletonOccurrence& GtsSkeletonOccurrence::operator=(const GtsSkeletonOccurrence&)     = default;
GtsSkeletonOccurrence::GtsSkeletonOccurrence(GtsSkeletonOccurrence&&) noexcept            = default;
GtsSkeletonOccurrence& GtsSkeletonOccurrence::operator=(GtsSkeletonOccurrence&&) noexcept = default;
