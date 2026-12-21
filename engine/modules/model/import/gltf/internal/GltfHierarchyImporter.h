#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "GtsModelDiagnostic.h"
#include "GtsNodeTransform.h"

struct GtsModelAsset;
struct GtsAnimationHierarchy;

namespace gts::gltf
{
    struct SourceDocument;

    struct GltfHierarchyImportResult
    {
        std::vector<std::shared_ptr<const GtsAnimationHierarchy>> hierarchies;
        // per definition, evaluation-node index -> original source node index
        // survives scene pruning; not a canonical identity or occurrence table
        std::vector<std::vector<uint32_t>> sourceNodes;
    };

    // source-node indices remain intact here; caller remaps correspondence
    // together with model nodes after selected-scene pruning
    GltfHierarchyImportResult importHierarchiesAndSkins(const SourceDocument&                     data,
                                                        GtsModelAsset&                            model,
                                                        const std::vector<GtsNodeLocalTransform>& localTransforms,
                                                        const std::vector<uint32_t>&              nodeSkins,
                                                        const std::vector<bool>&                  active,
                                                        std::vector<GtsModelDiagnostic>&          diagnostics);
} // namespace gts::gltf
