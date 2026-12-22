#pragma once
#include "GtsKey.h"

struct GtsKeyEvent
{
    GtsKey key     = GtsKey::Unknown;
    bool   pressed = false;
    int    mods    = 0;
    // Committed characters share the key queue to preserve their order relative to editing keys.
    char32_t textCodepoint = 0;
};
