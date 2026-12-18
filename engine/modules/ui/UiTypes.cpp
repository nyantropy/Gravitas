#include "UiTypes.h"

UiDirtyFlags operator|(UiDirtyFlags lhs, UiDirtyFlags rhs)
{
    return static_cast<UiDirtyFlags>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
}

UiDirtyFlags& operator|=(UiDirtyFlags& lhs, UiDirtyFlags rhs)
{
    lhs = lhs | rhs;
    return lhs;
}

bool hasFlag(UiDirtyFlags value, UiDirtyFlags flag)
{
    return (static_cast<uint8_t>(value) & static_cast<uint8_t>(flag)) != 0;
}
