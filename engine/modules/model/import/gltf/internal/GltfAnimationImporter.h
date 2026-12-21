#pragma once

#include <vector>

#include "GtsAnimationClipAsset.h"

namespace gts::gltf
{
    struct SourceDocument;
    struct GltfHierarchyImportResult;

    std::vector<GtsAnimationClipAsset> importAnimations(const SourceDocument&            data,
                                                        const GltfHierarchyImportResult& extracted);
} // namespace gts::gltf
