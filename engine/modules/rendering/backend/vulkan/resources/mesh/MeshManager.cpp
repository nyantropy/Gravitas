#include "MeshManager.h"
#include <bit>
#include <chrono>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#include "BufferUtil.h"
#include "MeshGeometryProcessor.h"
#include "MeshResource.h"
#include "RuntimeAssetPolicy.h"
#include "RuntimeMeshLoading.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

void MeshManager::destroyBuffer(VkBuffer& buffer, VkDeviceMemory& memory)
{
    if (buffer != VK_NULL_HANDLE)
    {
        vkDestroyBuffer(backendContext.device(), buffer, nullptr);
        buffer = VK_NULL_HANDLE;
    }
    if (memory != VK_NULL_HANDLE)
    {
        vkFreeMemory(backendContext.device(), memory, nullptr);
        memory = VK_NULL_HANDLE;
    }
}

void MeshManager::writeHostVisibleBuffer(VkDeviceMemory memory, const void* source, VkDeviceSize bytes)
{
    if (bytes == 0 || source == nullptr || memory == VK_NULL_HANDLE)
        return;

    void* data = nullptr;
    requireVulkanSuccess(vkMapMemory(backendContext.device(), memory, 0, bytes, 0, &data),
                         "failed to map procedural mesh buffer");
    std::memcpy(data, source, static_cast<size_t>(bytes));
    vkUnmapMemory(backendContext.device(), memory);
}

VkDeviceSize MeshManager::ensureProceduralBufferCapacity(VkBuffer&          buffer,
                                                         VkDeviceMemory&    memory,
                                                         VkDeviceSize&      capacity,
                                                         VkDeviceSize       requiredBytes,
                                                         VkBufferUsageFlags usage)
{
    if (requiredBytes <= capacity && buffer != VK_NULL_HANDLE)
        return 0;
    if (requiredBytes == 0)
        throw std::invalid_argument("cannot create an empty procedural mesh buffer");
    const auto   start        = std::chrono::steady_clock::now();
    VkDeviceSize nextCapacity = capacity == 0 ? 256 : capacity;
    while (nextCapacity < requiredBytes)
    {
        if (nextCapacity > std::numeric_limits<VkDeviceSize>::max() / 2)
        {
            nextCapacity = requiredBytes;
            break;
        }
        nextCapacity *= 2;
    }
    VkBuffer       nextBuffer = VK_NULL_HANDLE;
    VkDeviceMemory nextMemory = VK_NULL_HANDLE;
    BufferUtil::createBuffer(backendContext.device(),
                             backendContext.physicalDevice(),
                             nextCapacity,
                             usage,
                             VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                             nextBuffer,
                             nextMemory);
    destroyBuffer(buffer, memory);
    buffer   = nextBuffer;
    memory   = nextMemory;
    capacity = nextCapacity;
    proceduralMetrics.resourceAllocationCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
    return nextCapacity;
}

MeshManager::MeshManager(VulkanBackendContext& backendContext) : backendContext(backendContext) {}

MeshManager::~MeshManager()
{
    for (auto& pair : idToMesh)
    {
        MeshResource* mesh = pair.second.get();

        destroyBuffer(mesh->vertexBuffer, mesh->vertexMemory);
        destroyBuffer(mesh->indexBuffer, mesh->indexMemory);
    }

    idToMesh.clear();
    pathToID.clear();
    proceduralMeshIDs.clear();
}

mesh_id_type MeshManager::loadMesh(const std::string& path)
{
    auto it = pathToID.find(path);
    if (it != pathToID.end())
        return it->second;

    const auto        resolved = gts::rendering::resolveRuntimeMeshPath(path);
    const bool        cooked   = gts::assets::isCookedMeshAssetPath(resolved);
    const std::string loadPath = cooked ? resolved.string() : path;
    if (!cooked)
    {
        const auto cookedPath = gts::assets::expectedCookedMeshAssetPath(path);

        if (sourceFallbackWarnings.insert(path).second)
        {
            std::cerr << "[assets] Cooked mesh missing; falling back to runtime source loading.\n"
                      << "  Source asset: " << path << "\n"
                      << "  Expected cooked asset: " << cookedPath.string() << "\n"
                      << "  Fix: run assetc for this source asset or enable the build-time cooker.\n"
                      << "  Set GTS_RUNTIME_ASSET_POLICY=strict to make this a fatal error.\n";
        }
    }
    if (loadPath != path)
    {
        auto cookedIt = pathToID.find(loadPath);
        if (cookedIt != pathToID.end())
        {
            pathToID[path] = cookedIt->second;
            return cookedIt->second;
        }
    }

    auto mesh = std::make_unique<MeshResource>();

    std::vector<GtsModelDiagnostic> diagnostics;
    auto                            asset = gts::rendering::loadRuntimeMeshAsset(loadPath, diagnostics);
    for (const auto& diagnostic : diagnostics)
        std::cerr << "[assets] " << diagnostic.code << ": " << diagnostic.message << '\n';

    mesh->metadata  = {asset.attributes,
                       static_cast<uint32_t>(asset.vertices.size()),
                       static_cast<uint32_t>(asset.indices.size()),
                       asset.generatedNormals,
                       asset.generatedTangents};
    mesh->vertices  = std::move(asset.vertices);
    mesh->indices   = std::move(asset.indices);
    mesh->submeshes = std::move(asset.submeshes);

    uploadMeshBuffers(*mesh, mesh->vertices, mesh->indices);

    mesh_id_type id = nextID++;
    idToMesh[id]    = std::move(mesh);
    pathToID[path]  = id;
    if (loadPath != path)
        pathToID[loadPath] = id;

    return id;
}

mesh_id_type MeshManager::realizeGeometry(std::shared_ptr<const GtsRealizedGeometry> geometry)
{
    if (!geometry || geometry->profile() != GtsGeometryProfile::Static)
        throw std::runtime_error("Static GPU resource requires static realized geometry");
    if (auto found = realizedMeshes.find(geometry.get()); found != realizedMeshes.end())
        return found->second;
    auto mesh              = std::make_unique<MeshResource>();
    mesh->realizedGeometry = geometry;
    mesh->metadata         = geometry->metadata();
    uploadMeshBuffers(*mesh, geometry->staticVertices(), geometry->indices());
    const auto id                  = nextID++;
    idToMesh[id]                   = std::move(mesh);
    realizedMeshes[geometry.get()] = id;
    return id;
}

const MeshResource* MeshManager::getMesh(mesh_id_type id) const
{
    auto it = idToMesh.find(id);
    if (it != idToMesh.end())
        return it->second.get();
    return nullptr; // invalid ID
}

void MeshManager::beginProceduralMeshUpdateBatch(uint32_t)
{
    proceduralUpdateBatchDepth += 1;
    proceduralUpdateSafetyWaitPerformed = false;
}

void MeshManager::endProceduralMeshUpdateBatch()
{
    if (proceduralUpdateBatchDepth > 0)
        proceduralUpdateBatchDepth -= 1;
    if (proceduralUpdateBatchDepth == 0)
        proceduralUpdateSafetyWaitPerformed = false;
}

ProceduralMeshUploadMetrics MeshManager::takeProceduralMeshUploadMetrics()
{
    ProceduralMeshUploadMetrics result = proceduralMetrics;
    proceduralMetrics                  = {};
    return result;
}

mesh_id_type MeshManager::getOrCreateQuadMesh(float width, float height)
{
    const uint64_t key =
        (static_cast<uint64_t>(std::bit_cast<uint32_t>(width)) << 32) | std::bit_cast<uint32_t>(height);

    auto it = quadMeshCache.find(key);
    if (it != quadMeshCache.end())
        return it->second;

    const float                  hw      = width * 0.5f;
    const float                  hh      = height * 0.5f;
    const glm::vec3              normal  = {0.0f, 0.0f, 1.0f};
    const glm::vec4              tangent = {1.0f, 0.0f, 0.0f, -1.0f};
    const glm::vec4              color   = {1.0f, 1.0f, 1.0f, 1.0f};
    std::vector<GtsStaticVertex> verts   = {
        {{-hw, hh, 0.0f}, normal, tangent, color, {0.0f, 0.0f}},
        {{hw, hh, 0.0f}, normal, tangent, color, {1.0f, 0.0f}},
        {{hw, -hh, 0.0f}, normal, tangent, color, {1.0f, 1.0f}},
        {{-hw, -hh, 0.0f}, normal, tangent, color, {0.0f, 1.0f}},
    };
    std::vector<uint32_t> idxs = {0, 1, 2, 0, 2, 3};

    auto mesh      = std::make_unique<MeshResource>();
    mesh->vertices = verts;
    mesh->indices  = idxs;
    mesh->metadata = gts::rendering::standardGeneratedMeshMetadata(verts.size(), idxs.size());

    uploadMeshBuffers(*mesh, mesh->vertices, mesh->indices);

    mesh_id_type id    = nextID++;
    idToMesh[id]       = std::move(mesh);
    quadMeshCache[key] = id;
    return id;
}

mesh_id_type MeshManager::uploadProceduralMesh(mesh_id_type                        existingId,
                                               const std::vector<GtsStaticVertex>& vertices,
                                               const std::vector<uint32_t>&        indices,
                                               VertexAttributeFlags                sourceAttributes)
{
    proceduralMetrics.uploadCalls += 1;

    MeshResource* mesh      = nullptr;
    bool          createNew = existingId == 0;
    if (existingId != 0)
    {
        auto it = idToMesh.find(existingId);
        if (it == idToMesh.end())
            createNew = true;
        else
            mesh = it->second.get();
    }

    mesh_id_type id = existingId;
    if (createNew)
    {
        auto ownedMesh = std::make_unique<MeshResource>();
        mesh           = ownedMesh.get();
        id             = nextID++;
        idToMesh[id]   = std::move(ownedMesh);
        proceduralMeshIDs.insert(id);
        proceduralMetrics.gpuAllocations += 1;
    }
    else
    {
        if (proceduralUpdateBatchDepth == 0 || !proceduralUpdateSafetyWaitPerformed)
        {
            requireVulkanSuccess(vkQueueWaitIdle(backendContext.graphicsQueue()),
                                 "failed to wait before updating procedural mesh");
            if (proceduralUpdateBatchDepth > 0)
                proceduralUpdateSafetyWaitPerformed = true;
        }
    }

    const auto copyStart = std::chrono::steady_clock::now();
    mesh->vertices       = vertices;
    mesh->indices        = indices;
    proceduralMetrics.temporaryCopyCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - copyStart).count();
    proceduralMetrics.cpuBytesCopied += static_cast<uint64_t>(vertices.size() * sizeof(GtsStaticVertex)) +
                                        static_cast<uint64_t>(indices.size() * sizeof(uint32_t));

    const auto prepareStart = std::chrono::steady_clock::now();
    mesh->metadata          = gts::rendering::prepareMeshGeometry(mesh->vertices, mesh->indices, sourceAttributes);
    proceduralMetrics.geometryPreparationCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - prepareStart).count();
    proceduralMetrics.generatedNormals += mesh->metadata.generatedNormals ? 1u : 0u;
    proceduralMetrics.generatedTangents += mesh->metadata.generatedTangents ? 1u : 0u;
    proceduralMetrics.verticesProcessed += mesh->vertices.size();
    proceduralMetrics.indicesProcessed += mesh->indices.size();

    const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(mesh->vertices.size() * sizeof(GtsStaticVertex));
    const VkDeviceSize indexBytes  = static_cast<VkDeviceSize>(mesh->indices.size() * sizeof(uint32_t));
    const bool         vertexFits  = mesh->vertexBuffer != VK_NULL_HANDLE && vertexBytes <= mesh->vertexCapacityBytes;
    const bool         indexFits   = mesh->indexBuffer != VK_NULL_HANDLE && indexBytes <= mesh->indexCapacityBytes;
    const bool         reallocated = !createNew && (!vertexFits || !indexFits);

    proceduralMetrics.vertexBytesAllocated += ensureProceduralBufferCapacity(mesh->vertexBuffer,
                                                                             mesh->vertexMemory,
                                                                             mesh->vertexCapacityBytes,
                                                                             vertexBytes,
                                                                             VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    proceduralMetrics.indexBytesAllocated += ensureProceduralBufferCapacity(
        mesh->indexBuffer, mesh->indexMemory, mesh->indexCapacityBytes, indexBytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

    const auto vertexUploadStart = std::chrono::steady_clock::now();
    writeHostVisibleBuffer(mesh->vertexMemory, mesh->vertices.data(), vertexBytes);
    proceduralMetrics.vertexUploadCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - vertexUploadStart).count();

    const auto indexUploadStart = std::chrono::steady_clock::now();
    writeHostVisibleBuffer(mesh->indexMemory, mesh->indices.data(), indexBytes);
    proceduralMetrics.indexUploadCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - indexUploadStart).count();

    proceduralMetrics.vertexBytesUploaded += static_cast<uint64_t>(vertexBytes);
    proceduralMetrics.indexBytesUploaded += static_cast<uint64_t>(indexBytes);
    if (reallocated)
        proceduralMetrics.gpuReallocations += 1;
    else if (!createNew)
        proceduralMetrics.inPlaceUpdates += 1;
    return id;
}

void MeshManager::destroyProceduralMesh(mesh_id_type id)
{
    if (id == 0 || !proceduralMeshIDs.contains(id))
        return;

    auto it = idToMesh.find(id);
    if (it == idToMesh.end())
    {
        proceduralMeshIDs.erase(id);
        return;
    }

    MeshResource* mesh = it->second.get();

    // Dungeon floor rebuilds can remove many procedural renderables
    // while the previous frame is still submitted. Match the update
    // path's lifetime guarantee before freeing buffers referenced by
    // recorded draw commands.
    requireVulkanSuccess(vkQueueWaitIdle(backendContext.graphicsQueue()),
                         "failed to wait before releasing procedural mesh");

    destroyBuffer(mesh->vertexBuffer, mesh->vertexMemory);
    destroyBuffer(mesh->indexBuffer, mesh->indexMemory);

    idToMesh.erase(it);
    proceduralMeshIDs.erase(id);
}

void MeshManager::uploadMeshBuffers(MeshResource&                    mesh,
                                    std::span<const GtsStaticVertex> vertices,
                                    std::span<const uint32_t>        indices)
{
    try
    {
        BufferUtil::createVertexBuffer(backendContext.device(),
                                       backendContext.physicalDevice(),
                                       backendContext.commandPool(),
                                       backendContext.graphicsQueue(),
                                       vertices,
                                       mesh.vertexBuffer,
                                       mesh.vertexMemory);
        BufferUtil::createIndexBuffer(backendContext.device(),
                                      backendContext.commandPool(),
                                      backendContext.graphicsQueue(),
                                      backendContext.physicalDevice(),
                                      indices,
                                      mesh.indexBuffer,
                                      mesh.indexMemory);
    }
    catch (...)
    {
        destroyBuffer(mesh.vertexBuffer, mesh.vertexMemory);
        destroyBuffer(mesh.indexBuffer, mesh.indexMemory);
        throw;
    }
}
