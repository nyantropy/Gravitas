#pragma once
#include "GtsRealizedGeometry.h"

#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <vulkan/vulkan.h>
#include "IResourceProvider.h"
#include "ResourceTypes.h"

class VulkanBackendContext;
struct MeshResource;

// The borrowed backend/pool and submitted GPU uses must outlive these owned resources.
class MeshManager
{
    private:
    VulkanBackendContext&                                           backendContext;
    std::unordered_map<std::string, mesh_id_type>                   pathToID;
    std::unordered_map<mesh_id_type, std::unique_ptr<MeshResource>> idToMesh;
    std::unordered_set<mesh_id_type>                                proceduralMeshIDs;
    std::unordered_set<std::string>                                 sourceFallbackWarnings;
    // Shared quad meshes: keyed by packed float bits (width << 32 | height).
    // These are never in proceduralMeshIDs, so destroyProceduralMesh won't free them.
    std::unordered_map<uint64_t, mesh_id_type>                   quadMeshCache;
    std::unordered_map<const GtsRealizedGeometry*, mesh_id_type> realizedMeshes;
    mesh_id_type                                                 nextID = 1; // start from 1, 0 = invalid
    ProceduralMeshUploadMetrics                                  proceduralMetrics;
    uint32_t                                                     proceduralUpdateBatchDepth          = 0;
    bool                                                         proceduralUpdateSafetyWaitPerformed = false;

    void destroyBuffer(VkBuffer& buffer, VkDeviceMemory& memory);

    void
    uploadMeshBuffers(MeshResource& mesh, std::span<const GtsStaticVertex> vertices, std::span<const uint32_t> indices);
    VkDeviceSize ensureProceduralBufferCapacity(VkBuffer&          buffer,
                                                VkDeviceMemory&    memory,
                                                VkDeviceSize&      capacity,
                                                VkDeviceSize       requiredBytes,
                                                VkBufferUsageFlags usage);
    void         writeHostVisibleBuffer(VkDeviceMemory memory, const void* source, VkDeviceSize bytes);

    public:
    explicit MeshManager(VulkanBackendContext& backendContext);

    ~MeshManager();

    // load mesh if not loaded, return mesh ID
    mesh_id_type loadMesh(const std::string& path);

    // Stable definition identity, retained by MeshResource until manager shutdown.
    mesh_id_type realizeGeometry(std::shared_ptr<const GtsRealizedGeometry> geometry);

    // resolve ID to MeshResource
    const MeshResource* getMesh(mesh_id_type id) const;

    void beginProceduralMeshUpdateBatch(uint32_t);

    void endProceduralMeshUpdateBatch();

    ProceduralMeshUploadMetrics takeProceduralMeshUploadMetrics();

    // Returns a shared mesh ID for an axis-aligned quad of the given dimensions.
    // Same (width, height) → same mesh ID, so all identically-sized quads share
    // one vertex/index buffer and can be batched via instanced drawing.
    // The returned ID is NOT in proceduralMeshIDs; it lives until the MeshManager
    // is destroyed and must NOT be passed to destroyProceduralMesh.
    mesh_id_type getOrCreateQuadMesh(float width, float height);

    // Create or update a GPU mesh from CPU-generated vertex/index data.
    // Procedural meshes keep stable mesh IDs and host-visible GPU buffers.
    // Existing buffers are reused when the new logical data fits capacity;
    // capacity grows independently for vertices and indices.
    mesh_id_type uploadProceduralMesh(mesh_id_type                        existingId,
                                      const std::vector<GtsStaticVertex>& vertices,
                                      const std::vector<uint32_t>&        indices,
                                      VertexAttributeFlags                sourceAttributes = UnlitVertexAttributes);

    void destroyProceduralMesh(mesh_id_type id);
};
