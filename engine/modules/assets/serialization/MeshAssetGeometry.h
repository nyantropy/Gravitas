#pragma once

#include "Appearance.h"
#include "AssetTypes.h"

namespace gts::rendering
{
    std::string resolveSubmeshMaterialPath(const std::string& meshPath, const AssetReference& material);
    std::vector<gts::assets::AppearancePart> loadMeshAppearanceParts(const std::string& path);

    AssetBounds computeAssetBounds(const std::vector<GtsStaticVertex>& vertices);

    MeshGeometryMetadata meshMetadataFromAssetData(const MeshAssetData& asset);

} // namespace gts::rendering
