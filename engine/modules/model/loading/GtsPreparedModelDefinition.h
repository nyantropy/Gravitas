#pragma once

#include <filesystem>
#include <array>

#include "AssetTypes.h"
#include "GtsModelAsset.h"

// CPU definition supplied by cooked static content. Vertices remain prepared;
// material/dependency references remain unresolved until realization.
struct GtsPreparedModelDefinition
{
    std::filesystem::path         referenceDirectory;
    std::array<GtsModelNode, 1>   nodes;
    std::array<uint32_t, 1>       rootNodes{0};
    gts::rendering::MeshAssetData mesh;
};
