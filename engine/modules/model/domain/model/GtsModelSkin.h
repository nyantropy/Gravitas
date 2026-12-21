#pragma once

#include <cstdint>
#include <limits>

#include "GtsSkinBinding.h"

struct GtsModelSkinBinding
{
    static constexpr uint32_t InvalidHierarchyUseIndex = std::numeric_limits<uint32_t>::max();

    GtsSkinBinding binding;
    uint32_t       hierarchyUseIndex = InvalidHierarchyUseIndex;
};
