#include "MeshManager.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <chrono>
#include <cstring>
#include <iostream>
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

VkDeviceSize MeshManager::ensureProceduralBufferCapacity(MeshBufferRange& range, VkDeviceSize requiredBytes)
{
    if (!requiredBytes)
        throw std::invalid_argument("cannot create an empty procedural mesh buffer");
    if (requiredBytes <= range.capacity)
        return 0;
    const auto start       = std::chrono::steady_clock::now();
    const auto replacement = proceduralPool.allocate(requiredBytes);
    proceduralPool.retire(range);
    range = replacement;
    proceduralMetrics.resourceAllocationCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
    return range.capacity;
}

MeshManager::MeshManager(VulkanBackendContext& backendContext)
    : backendContext(backendContext), proceduralPool(backendContext)
{
}

void MeshManager::beginFrame(uint32_t frame)
{
    proceduralPool.beginFrame(frame);
}

MeshManager::~MeshManager()
{
    for (auto& pair : idToMesh)
    {
        if (proceduralMeshIDs.contains(pair.first))
            continue;
        MeshResource* mesh = pair.second.get();

        destroyBuffer(mesh->vertexRange.buffer, mesh->vertexMemory);
        destroyBuffer(mesh->indexRange.buffer, mesh->indexMemory);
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
    std::vector<uint32_t> idxs = {0, 2, 1, 0, 3, 2};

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
        else if (!proceduralMeshIDs.contains(existingId))
            throw std::invalid_argument("Cannot update a static mesh through a procedural upload");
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

    const auto copyStart      = std::chrono::steady_clock::now();
    const bool indicesChanged = createNew || mesh->indices != indices;
    if (indicesChanged)
    {
        mesh->indices = indices;
        proceduralMetrics.cpuBytesCopied += indices.size() * sizeof(uint32_t);
    }

    // Generated shading depends on positions, UVs and connectivity. Authored normals
    // and tangents, and inputs requiring defaults, go through geometry preparation.
    const bool colorsOnly = !indicesChanged && sourceAttributes == UnlitVertexAttributes &&
                            mesh->metadata.attributes == StandardVertexAttributes && mesh->metadata.generatedNormals &&
                            mesh->metadata.generatedTangents &&
                            std::ranges::equal(vertices,
                                               mesh->vertices,
                                               [](const auto& vertex, const auto& prepared)
                                               {
                                                   const auto& color = vertex.color;
                                                   return vertex.pos == prepared.pos &&
                                                          vertex.texCoord == prepared.texCoord &&
                                                          std::isfinite(color.r) && std::isfinite(color.g) &&
                                                          std::isfinite(color.b) && std::isfinite(color.a);
                                               });
    if (colorsOnly)
    {
        for (size_t i = 0; i < vertices.size(); ++i)
            mesh->vertices[i].color = vertices[i].color;
        proceduralMetrics.cpuBytesCopied += vertices.size() * sizeof(glm::vec4);
    }
    else
    {
        mesh->vertices = vertices;
        proceduralMetrics.cpuBytesCopied += vertices.size() * sizeof(GtsStaticVertex);
    }
    proceduralMetrics.temporaryCopyCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - copyStart).count();

    if (!colorsOnly)
    {
        const auto prepareStart = std::chrono::steady_clock::now();
        mesh->metadata          = gts::rendering::prepareMeshGeometry(mesh->vertices, mesh->indices, sourceAttributes);
        proceduralMetrics.geometryPreparationCpuMs +=
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - prepareStart).count();
        proceduralMetrics.generatedNormals += mesh->metadata.generatedNormals ? 1u : 0u;
        proceduralMetrics.generatedTangents += mesh->metadata.generatedTangents ? 1u : 0u;
        proceduralMetrics.verticesProcessed += mesh->vertices.size();
        proceduralMetrics.indicesProcessed += mesh->indices.size();
    }

    const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(mesh->vertices.size() * sizeof(GtsStaticVertex));
    const VkDeviceSize indexBytes  = static_cast<VkDeviceSize>(mesh->indices.size() * sizeof(uint32_t));
    const bool         reallocated =
        !createNew && (vertexBytes > mesh->vertexRange.capacity || indexBytes > mesh->indexRange.capacity);
    proceduralMetrics.vertexBytesAllocated += ensureProceduralBufferCapacity(mesh->vertexRange, vertexBytes);
    proceduralMetrics.indexBytesAllocated += ensureProceduralBufferCapacity(mesh->indexRange, indexBytes);

    const auto vertexUploadStart = std::chrono::steady_clock::now();
    std::memcpy(mesh->vertexRange.mapped, mesh->vertices.data(), vertexBytes);
    proceduralMetrics.vertexUploadCpuMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - vertexUploadStart).count();

    proceduralMetrics.vertexBytesUploaded += vertexBytes;

    if (indicesChanged)
    {
        const auto indexUploadStart = std::chrono::steady_clock::now();
        std::memcpy(mesh->indexRange.mapped, mesh->indices.data(), indexBytes);
        proceduralMetrics.indexUploadCpuMs +=
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - indexUploadStart).count();
        proceduralMetrics.indexBytesUploaded += indexBytes;
    }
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
    // Retire both ranges against the frame fence instead of draining the graphics queue.
    proceduralPool.retire(mesh->vertexRange);
    proceduralPool.retire(mesh->indexRange);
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
                                       mesh.vertexRange.buffer,
                                       mesh.vertexMemory);
        BufferUtil::createIndexBuffer(backendContext.device(),
                                      backendContext.commandPool(),
                                      backendContext.graphicsQueue(),
                                      backendContext.physicalDevice(),
                                      indices,
                                      mesh.indexRange.buffer,
                                      mesh.indexMemory);
    }
    catch (...)
    {
        destroyBuffer(mesh.vertexRange.buffer, mesh.vertexMemory);
        destroyBuffer(mesh.indexRange.buffer, mesh.indexMemory);
        throw;
    }
}
