#pragma once

#include <cstdint>
#include <optional>
#include <vector>
#include "AssetTypes.h"
#include "GtsModelImportBundle.h"

namespace gts::rendering
{
    // V2 contains the complete model, including its images. V1 uses the static dependency loader.
    std::vector<uint8_t>                serializeAnimatedModel(GtsModelImportBundle bundle, AssetId id);
    std::optional<GtsModelImportBundle> deserializeAnimatedModel(const std::vector<uint8_t>& bytes);
} // namespace gts::rendering
