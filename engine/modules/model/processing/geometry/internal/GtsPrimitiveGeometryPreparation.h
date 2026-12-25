#pragma once

#include <vector>
#include "GtsStaticVertex.h"
#include "GtsGeometryMetadata.h"
#include "GtsModelAsset.h"

namespace gtsGeometryPreparationDetail
{
    struct PrimitiveGeometry
    {
        std::vector<GtsStaticVertex> vertices;
        std::vector<uint32_t>        indices;
        MeshGeometryMetadata         metadata;
    };

    // Input must already pass primitive/profile validation. Skin streams are handled by the caller.
    const std::vector<glm::vec3>& primitivePositions(const GtsModelPrimitive& primitive);
    PrimitiveGeometry             preparePrimitiveGeometry(const GtsModelPrimitive& primitive);
    std::vector<GtsMorphTarget>   prepareMorphTargets(const GtsModelMesh& mesh);
} // namespace gtsGeometryPreparationDetail
