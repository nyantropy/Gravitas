#include "GtsAnimationOccurrence.h"
#include "GtsModelBindingPalette.h"

uint32_t GtsAnimationOccurrence::hierarchyUseIndex() const
{
    return useIndex;
}

uint64_t GtsAnimationOccurrence::seekRevision() const
{
    return seekVersion;
}

uint64_t GtsAnimationOccurrence::cutRevision() const
{
    return cutVersion;
}

const GtsAnimationHierarchy& GtsAnimationOccurrence::hierarchy() const
{
    return *definition;
}

const GtsAnimationPose& GtsAnimationOccurrence::pose() const
{
    return *state.pose;
}

const GtsAnimationPlayback& GtsAnimationOccurrence::playback() const
{
    return state;
}

const std::optional<GtsModelClipReference>& GtsAnimationOccurrence::activeClip() const
{
    return clip;
}

const GtsAnimationOccurrence* GtsAnimationOccurrenceReference::get() const
{
    return lifetime.expired() ? nullptr : occurrence;
}

GtsAnimationOccurrence::GtsAnimationOccurrence()                                             = default;
GtsAnimationOccurrence::~GtsAnimationOccurrence()                                            = default;
GtsAnimationOccurrence::GtsAnimationOccurrence(const GtsAnimationOccurrence&)                = default;
GtsAnimationOccurrence& GtsAnimationOccurrence::operator=(const GtsAnimationOccurrence&)     = default;
GtsAnimationOccurrence::GtsAnimationOccurrence(GtsAnimationOccurrence&&) noexcept            = default;
GtsAnimationOccurrence& GtsAnimationOccurrence::operator=(GtsAnimationOccurrence&&) noexcept = default;
