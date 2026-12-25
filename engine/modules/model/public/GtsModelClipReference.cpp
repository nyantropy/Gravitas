#include "GtsModelClipReference.h"

uint32_t GtsModelClipReference::index() const
{
    return clipIndex;
}

float GtsModelClipReference::durationSeconds() const
{
    return duration;
}

const GtsModelResource* GtsModelClipReference::model() const
{
    return owner;
}

bool GtsModelClipLookupResult::succeeded() const
{
    return reference.has_value();
}

GtsModelClipReference::GtsModelClipReference(const GtsModelResource* owner, uint32_t index, float durationSeconds)
    : owner(owner), clipIndex(index), duration(durationSeconds)
{
}
