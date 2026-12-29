#pragma once

#include <optional>
#include <vector>

#include "AssetTypes.h"
#include "GtsModelDiagnostic.h"

struct GtsModelAsset;

namespace gts::rendering
{
    // Legacy mesh loading/cooking adapter only. Complete model resources use realizeGtsModel.
    // single-resource v1 realization accepts only one identity root per mesh
    // Development OBJ loading retains that constraint and supplies per-range attributes for v2.
    // empty material references leave source materials unresolved (development loading)
    // this basically converts meshes into a cpu structure for cooked storage
    std::optional<MeshAssetData> realizeGtsFlatStaticModel(const GtsModelAsset&               model,
                                                           std::vector<GtsModelDiagnostic>&   diagnostics,
                                                           const std::vector<AssetReference>& materials       = {},
                                                           const AssetReference&              defaultMaterial = {});
} // namespace gts::rendering
