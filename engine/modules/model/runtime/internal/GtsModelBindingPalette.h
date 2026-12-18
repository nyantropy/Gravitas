#pragma once

#include <cstdint>
#include "GtsSkinPalette.h"

struct GtsModelBindingPalette
{
    uint32_t       skinBindingIndex = 0;
    GtsSkinPalette palette;
};
