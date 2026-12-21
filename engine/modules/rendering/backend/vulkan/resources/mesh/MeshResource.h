#pragma once

#include <vector>
#include "GtsRealizedGeometry.h"
#include <vulkan/vulkan.h>

#include "AssetTypes.h"
#include "ProceduralMeshPool.h"
#include "MeshGeometryProcessor.h"
#include "GtsStaticVertex.h"
#include "GtsGeometryMetadata.h"

struct MeshResource
{
    std::vector<GtsStaticVertex>                  vertices;
    std::vector<uint32_t>                         indices;
    std::vector<gts::rendering::SubmeshAssetData> submeshes;
    MeshGeometryMetadata                          metadata;
    std::shared_ptr<const GtsRealizedGeometry>    realizedGeometry;

    MeshBufferRange vertexRange;
    MeshBufferRange indexRange;
    // Dedicated buffers own memory. Procedural ranges borrow their pool page.
    VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
    VkDeviceMemory indexMemory  = VK_NULL_HANDLE;

    void bindVertexAndIndexBuffers(VkCommandBuffer cmd) const;
};
