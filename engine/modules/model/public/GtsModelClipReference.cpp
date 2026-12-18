#include "GtsModelClipReference.h"

uint32_t GtsModelClipReference::index() const
{
    return clipIndex;
}

const GtsModelResource* GtsModelClipReference::model() const
{
    return owner;
}

bool GtsModelClipLookupResult::succeeded() const
{
    return reference.has_value();
}

GtsModelClipReference::GtsModelClipReference(const GtsModelResource* owner, uint32_t index)
    : owner(owner), clipIndex(index)
{
}
