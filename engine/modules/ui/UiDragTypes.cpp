#include "UiDragTypes.h"

bool UiDragPayload::empty() const
{
    return type.empty() && id == 0 && !object;
}

UiDragPayload::operator bool() const
{
    return !empty();
}
