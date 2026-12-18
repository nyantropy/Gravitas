#pragma once

#include "AssetTypes.h"

namespace gts::rendering
{
    AssetBounds computeAssetBounds(const std::vector<GtsStaticVertex>& vertices);

    MeshGeometryMetadata meshMetadataFromAssetData(const MeshAssetData& asset);

} // namespace gts::rendering
