#include "MeshBindingLifecycle.h"

#include "GeometryBounds.h"
#include "MaterialRuntime.h"
#include <stdexcept>

namespace gts::rendering
{
    namespace
    {
        void cleanupDynamicMeshBinding(ECSWorld&                      world,
                                       Entity                         entity,
                                       IResourceProvider*             resources,
                                       ECSWorld::EntityCommandBuffer& commands,
                                       MeshGpuComponent&              meshGpu,
                                       DynamicMeshSyncResult&         result)
        {
            const auto cleanupStart = std::chrono::steady_clock::now();
            releaseOwnedProceduralMesh(resources, meshGpu);
            meshGpu.boundStaticMesh = {};
            meshGpu.submeshMaterials.clear();
            meshGpu.boundQuadWidth              = 0.0f;
            meshGpu.boundQuadHeight             = 0.0f;
            meshGpu.boundDynamicGeometryVersion = 0;
            meshGpu.dynamicVertexCapacityBytes  = 0;
            meshGpu.dynamicIndexCapacityBytes   = 0;
            meshGpu.dynamicVertexUsedBytes      = 0;
            meshGpu.dynamicIndexUsedBytes       = 0;
            writeMeshGpu(world, commands, entity, meshGpu);
            result.cleanupCpuMs =
                std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - cleanupStart).count();

            const auto invalidationStart = std::chrono::steady_clock::now();
            markMeshRepresentationDirty(world, entity);
            queueRenderObjectRefresh(world, entity);
            result.invalidationCpuMs =
                std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - invalidationStart).count();
            result.renderableInvalidated = true;
        }
    } // namespace

    uint32_t growDynamicMeshCapacity(uint32_t currentCapacity, uint32_t requiredBytes)
    {
        if (requiredBytes == 0)
            return 0;

        if (currentCapacity >= requiredBytes)
            return currentCapacity;

        uint64_t capacity = currentCapacity == 0 ? 256u : currentCapacity;
        while (capacity < requiredBytes)
            capacity *= 2u;

        return capacity > std::numeric_limits<uint32_t>::max() ? requiredBytes : static_cast<uint32_t>(capacity);
    }

    bool validDynamicMeshGeometry(const DynamicMeshComponent& mesh)
    {
        if (mesh.vertices.empty() || mesh.indices.empty())
            return false;

        for (const GtsStaticVertex& vertex : mesh.vertices)
        {
            if (!std::isfinite(vertex.pos.x) || !std::isfinite(vertex.pos.y) || !std::isfinite(vertex.pos.z))
            {
                return false;
            }
        }

        for (uint32_t index : mesh.indices)
        {
            if (index >= mesh.vertices.size())
                return false;
        }

        return true;
    }

    std::string resolveSubmeshMaterialPath(const std::string& meshPath, const AssetReference& material)
    {
        if (material.logicalPath.empty())
            return {};

        std::filesystem::path materialPath(material.logicalPath);
        if (materialPath.is_absolute())
            return materialPath.string();

        const std::filesystem::path meshParent = std::filesystem::path(meshPath).parent_path();
        if (meshParent.empty())
            return materialPath.string();

        return (meshParent / materialPath).lexically_normal().string();
    }

    void loadStaticMeshBinding(ECSWorld&                  world,
                               IResourceProvider&         resources,
                               const StaticMeshComponent& mesh,
                               MeshGpuComponent&          meshGpu)
    {
        meshGpu.meshID = resources.requestMesh(mesh.meshPath);
        meshGpu.submeshMaterials.clear();
        if (!mesh.useMeshMaterials || meshGpu.meshID == 0)
            return;

        const std::vector<SubmeshAssetData>* submeshes = resources.getMeshSubmeshes(meshGpu.meshID);
        if (submeshes == nullptr || submeshes->empty())
        {
            if (mesh.unlitTint)
                throw std::runtime_error("Missing mesh materials for unlit tint in " + mesh.meshPath);
            return;
        }

        meshGpu.submeshMaterials.reserve(submeshes->size());
        for (const SubmeshAssetData& submesh : *submeshes)
        {
            const std::string materialPath = resolveSubmeshMaterialPath(mesh.meshPath, submesh.material);
            if (materialPath.empty())
            {
                if (mesh.unlitTint)
                    throw std::runtime_error("Missing submesh material for unlit tint in " + mesh.meshPath);
                meshGpu.submeshMaterials.push_back({});
                continue;
            }

            try
            {
                auto handle = getOrCreateSharedCookedMaterial(world, materialPath);
                if (mesh.unlitTint)
                {
                    const auto* source = materialRuntime(world).getInstance(handle);
                    if (!source)
                        throw std::runtime_error("Missing cooked material for unlit tint in " + materialPath);

                    SurfaceMaterialDescriptor unlit;
                    unlit.texturePath = source->baseColorTexture.path;
                    unlit.baseColor   = *mesh.unlitTint * source->baseColor;
                    handle            = getOrCreateSharedSurfaceMaterial(world, unlit);
                }
                gts::rendering::MaterialRuntimeAccess::synchronizeGpuState(materialRuntime(world), handle, &resources);
                meshGpu.submeshMaterials.push_back(handle);
            }
            catch (const std::exception& error)
            {
                if (mesh.unlitTint)
                    throw;
                std::cerr << "[assets] Could not resolve cooked submesh material; "
                          << "falling back to the entity material.\n"
                          << "  Mesh asset: " << mesh.meshPath << "\n"
                          << "  Material asset: " << materialPath << "\n"
                          << "  Error: " << error.what() << "\n";
                meshGpu.submeshMaterials.push_back({});
            }
        }
    }

    void releaseOwnedProceduralMesh(IResourceProvider* resources, MeshGpuComponent& meshGpu)
    {
        if (resources == nullptr || !meshGpu.ownsProceduralMeshResource || meshGpu.meshID == 0)
            return;

        resources->releaseProceduralMesh(meshGpu.meshID);
        meshGpu.meshID                     = 0;
        meshGpu.ownsProceduralMeshResource = false;
    }

    void writeMeshGpu(ECSWorld&                      world,
                      ECSWorld::EntityCommandBuffer& commands,
                      Entity                         entity,
                      const MeshGpuComponent&        meshGpu)
    {
        if (world.hasComponent<MeshGpuComponent>(entity))
            world.getComponent<MeshGpuComponent>(entity) = meshGpu;
        else
            commands.addComponent<MeshGpuComponent>(entity, meshGpu);
    }

    void syncStaticMeshBinding(ECSWorld&                      world,
                               Entity                         entity,
                               IResourceProvider*             resources,
                               ECSWorld::EntityCommandBuffer& commands)
    {
        if (resources == nullptr || !world.hasComponent<StaticMeshComponent>(entity))
            return;

        const StaticMeshComponent& mesh    = world.getComponent<StaticMeshComponent>(entity);
        MeshGpuComponent           meshGpu = world.hasComponent<MeshGpuComponent>(entity)
                                                 ? world.getComponent<MeshGpuComponent>(entity)
                                                 : MeshGpuComponent{};

        if (mesh == meshGpu.boundStaticMesh && meshGpu.meshID != 0 && !meshGpu.ownsProceduralMeshResource)
        {
            return;
        }

        releaseOwnedProceduralMesh(resources, meshGpu);
        loadStaticMeshBinding(world, *resources, mesh, meshGpu);
        meshGpu.ownsProceduralMeshResource      = false;
        meshGpu.boundStaticMesh                 = mesh;
        meshGpu.boundQuadWidth                  = 0.0f;
        meshGpu.boundQuadHeight                 = 0.0f;
        meshGpu.boundDynamicGeometryVersion     = 0;
        meshGpu.attemptedDynamicGeometryVersion = 0;
        meshGpu.dynamicVertexCapacityBytes      = 0;
        meshGpu.dynamicIndexCapacityBytes       = 0;
        meshGpu.dynamicVertexUsedBytes          = 0;
        meshGpu.dynamicIndexUsedBytes           = 0;

        writeMeshGpu(world, commands, entity, meshGpu);
        markMeshRepresentationDirty(world, entity);
        queueRenderObjectRefresh(world, entity);
    }

    void syncQuadMeshBinding(ECSWorld&                      world,
                             Entity                         entity,
                             IResourceProvider*             resources,
                             ECSWorld::EntityCommandBuffer& commands)
    {
        if (resources == nullptr || !world.hasComponent<QuadMeshComponent>(entity))
            return;

        const QuadMeshComponent& mesh    = world.getComponent<QuadMeshComponent>(entity);
        MeshGpuComponent         meshGpu = world.hasComponent<MeshGpuComponent>(entity)
                                               ? world.getComponent<MeshGpuComponent>(entity)
                                               : MeshGpuComponent{};

        const bool quadGeometryChanged = meshGpu.ownsProceduralMeshResource || mesh.width != meshGpu.boundQuadWidth ||
                                         mesh.height != meshGpu.boundQuadHeight || meshGpu.meshID == 0;
        if (!quadGeometryChanged)
            return;

        releaseOwnedProceduralMesh(resources, meshGpu);
        meshGpu.meshID                     = resources->getSharedQuadMesh(mesh.width, mesh.height);
        meshGpu.ownsProceduralMeshResource = false;
        meshGpu.boundStaticMesh            = {};
        meshGpu.submeshMaterials.clear();
        meshGpu.boundQuadWidth                  = mesh.width;
        meshGpu.boundQuadHeight                 = mesh.height;
        meshGpu.boundDynamicGeometryVersion     = 0;
        meshGpu.attemptedDynamicGeometryVersion = 0;
        meshGpu.dynamicVertexCapacityBytes      = 0;
        meshGpu.dynamicIndexCapacityBytes       = 0;
        meshGpu.dynamicVertexUsedBytes          = 0;
        meshGpu.dynamicIndexUsedBytes           = 0;

        writeMeshGpu(world, commands, entity, meshGpu);
        markMeshRepresentationDirty(world, entity);
        queueRenderObjectRefresh(world, entity);
    }

    DynamicMeshSyncResult syncDynamicMeshBinding(ECSWorld&                      world,
                                                 Entity                         entity,
                                                 IResourceProvider*             resources,
                                                 ECSWorld::EntityCommandBuffer& commands)
    {
        DynamicMeshSyncResult result;
        if (resources == nullptr || !world.hasComponent<DynamicMeshComponent>(entity))
            return result;

        const DynamicMeshComponent& mesh    = world.getComponent<DynamicMeshComponent>(entity);
        MeshGpuComponent            meshGpu = world.hasComponent<MeshGpuComponent>(entity)
                                                  ? world.getComponent<MeshGpuComponent>(entity)
                                                  : MeshGpuComponent{};

        result.visited     = true;
        result.vertexCount = static_cast<uint32_t>(mesh.vertices.size());
        result.indexCount  = static_cast<uint32_t>(mesh.indices.size());
        result.vertexBytes = static_cast<uint32_t>(mesh.vertices.size() * sizeof(GtsStaticVertex));
        result.indexBytes  = static_cast<uint32_t>(mesh.indices.size() * sizeof(uint32_t));

        const auto versionStart                  = std::chrono::steady_clock::now();
        const bool dynamicGeometryChanged        = !meshGpu.ownsProceduralMeshResource ||
                                                   mesh.geometryVersion != meshGpu.boundDynamicGeometryVersion ||
                                                   meshGpu.meshID == 0;
        const bool failedVersionAlreadyAttempted = meshGpu.meshID == 0 &&
                                                   meshGpu.attemptedDynamicGeometryVersion == mesh.geometryVersion &&
                                                   meshGpu.boundDynamicGeometryVersion != mesh.geometryVersion;
        result.versionCheckCpuMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - versionStart).count();

        if (!dynamicGeometryChanged)
        {
            result.skippedUnchanged = true;
            return result;
        }

        if (failedVersionAlreadyAttempted)
        {
            result.skippedFailedVersion = true;
            return result;
        }

        const auto validationStart = std::chrono::steady_clock::now();
        const bool valid           = validDynamicMeshGeometry(mesh);
        result.validationCpuMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - validationStart).count();

        meshGpu.attemptedDynamicGeometryVersion = mesh.geometryVersion;
        if (!valid)
        {
            cleanupDynamicMeshBinding(world, entity, resources, commands, meshGpu, result);
            result.invalid = true;
            return result;
        }

        result.processed        = true;
        const auto boundsStart  = std::chrono::steady_clock::now();
        result.boundsRecomputed = updateMeshBounds(world, entity, mesh.vertices);
        result.boundsCpuMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - boundsStart).count();

        result.allocated     = meshGpu.meshID == 0 || !meshGpu.ownsProceduralMeshResource;
        result.reallocated   = !result.allocated && (result.vertexBytes > meshGpu.dynamicVertexCapacityBytes ||
                                                     result.indexBytes > meshGpu.dynamicIndexCapacityBytes);
        result.inPlaceUpdate = !result.allocated && !result.reallocated;

        const mesh_id_type existingId  = meshGpu.ownsProceduralMeshResource ? meshGpu.meshID : 0;
        const auto         uploadStart = std::chrono::steady_clock::now();
        const mesh_id_type uploadedMeshId =
            resources->uploadProceduralMesh(existingId, mesh.vertices, mesh.indices, mesh.sourceAttributes);
        result.uploadCpuMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - uploadStart).count();

        if (uploadedMeshId == 0)
        {
            result.allocated     = false;
            result.reallocated   = false;
            result.inPlaceUpdate = false;

            cleanupDynamicMeshBinding(world, entity, resources, commands, meshGpu, result);
            return result;
        }

        meshGpu.meshID                     = uploadedMeshId;
        meshGpu.ownsProceduralMeshResource = true;
        meshGpu.boundStaticMesh            = {};
        meshGpu.submeshMaterials.clear();
        meshGpu.boundQuadWidth              = 0.0f;
        meshGpu.boundQuadHeight             = 0.0f;
        meshGpu.boundDynamicGeometryVersion = mesh.geometryVersion;
        meshGpu.dynamicVertexUsedBytes      = result.vertexBytes;
        meshGpu.dynamicIndexUsedBytes       = result.indexBytes;
        meshGpu.dynamicVertexCapacityBytes =
            growDynamicMeshCapacity(meshGpu.dynamicVertexCapacityBytes, result.vertexBytes);
        meshGpu.dynamicIndexCapacityBytes =
            growDynamicMeshCapacity(meshGpu.dynamicIndexCapacityBytes, result.indexBytes);

        const auto publicationStart = std::chrono::steady_clock::now();
        writeMeshGpu(world, commands, entity, meshGpu);
        result.publicationCpuMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - publicationStart).count();

        const auto invalidationStart = std::chrono::steady_clock::now();
        markMeshRepresentationDirty(world, entity);
        queueRenderObjectRefresh(world, entity);
        result.invalidationCpuMs =
            std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - invalidationStart).count();
        result.uploaded              = meshGpu.meshID != 0;
        result.renderableInvalidated = true;
        return result;
    }
} // namespace gts::rendering
