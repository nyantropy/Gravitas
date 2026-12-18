#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "GtsStaticVertex.h"
#include "GtsGeometryMetadata.h"

namespace gts::rendering
{
    MeshGeometryMetadata prepareMeshGeometry(std::vector<GtsStaticVertex>& vertices,
                                             const std::vector<uint32_t>&  indices,
                                             VertexAttributeFlags          sourceAttributes);
    MeshGeometryMetadata standardGeneratedMeshMetadata(size_t vertexCount, size_t indexCount);
} // namespace gts::rendering
