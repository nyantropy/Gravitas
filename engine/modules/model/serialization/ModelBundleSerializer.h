#pragma once

#include <cstdint>
#include <vector>
#include "AssetTypes.h"
#include "GtsModelImportBundle.h"

namespace gts::rendering
{
    // V2 contains the complete model, including its images. V1 uses the static dependency loader.
    // The dependency-based V1 encoding is retired. Recook old packages from source.
    inline constexpr uint16_t ModelAssetFormatVersion = 2;

    std::vector<uint8_t> serializeModelBundle(GtsModelImportBundle bundle, AssetId id);
    GtsModelImportBundle deserializeModelBundle(const std::vector<uint8_t>& bytes);
} // namespace gts::rendering
