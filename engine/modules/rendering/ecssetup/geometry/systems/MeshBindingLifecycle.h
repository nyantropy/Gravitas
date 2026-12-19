#pragma once

#include "MaterialRuntimeAccess.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>

#include "AssetTypes.h"
#include "BoundsComponent.h"
#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "IResourceProvider.h"
#include "MaterialReferenceHelpers.h"
#include "MeshGpuComponent.h"
#include "QuadMeshComponent.h"
#include "StaticMeshComponent.h"

namespace gts::rendering
{
    struct DynamicMeshSyncResult
    {
        bool     visited               = false;
        bool     skippedUnchanged      = false;
        bool     skippedFailedVersion  = false;
        bool     processed             = false;
        bool     invalid               = false;
        bool     uploaded              = false;
        bool     boundsRecomputed      = false;
        bool     allocated             = false;
        bool     reallocated           = false;
        bool     inPlaceUpdate         = false;
        bool     renderableInvalidated = false;
        uint32_t vertexCount           = 0;
        uint32_t indexCount            = 0;
        uint32_t vertexBytes           = 0;
        uint32_t indexBytes            = 0;
        float    versionCheckCpuMs     = 0.0f;
        float    validationCpuMs       = 0.0f;
        float    boundsCpuMs           = 0.0f;
        float    uploadCpuMs           = 0.0f;
        float    publicationCpuMs      = 0.0f;
        float    invalidationCpuMs     = 0.0f;
        float    cleanupCpuMs          = 0.0f;
    };

    uint32_t growDynamicMeshCapacity(uint32_t currentCapacity, uint32_t requiredBytes);

    bool validDynamicMeshGeometry(const DynamicMeshComponent& mesh);

    std::string resolveSubmeshMaterialPath(const std::string& meshPath, const AssetReference& material);

    void resolveStaticMeshSubmeshMaterials(ECSWorld&          world,
                                           IResourceProvider* resources,
                                           const std::string& meshPath,
                                           MeshGpuComponent&  meshGpu);

    void releaseOwnedProceduralMesh(IResourceProvider* resources, MeshGpuComponent& meshGpu);

    void writeMeshGpu(ECSWorld&                      world,
                      ECSWorld::EntityCommandBuffer& commands,
                      Entity                         entity,
                      const MeshGpuComponent&        meshGpu);

    void syncStaticMeshBinding(ECSWorld&                      world,
                               Entity                         entity,
                               IResourceProvider*             resources,
                               ECSWorld::EntityCommandBuffer& commands);

    void syncQuadMeshBinding(ECSWorld&                      world,
                             Entity                         entity,
                             IResourceProvider*             resources,
                             ECSWorld::EntityCommandBuffer& commands);

    DynamicMeshSyncResult syncDynamicMeshBinding(ECSWorld&                      world,
                                                 Entity                         entity,
                                                 IResourceProvider*             resources,
                                                 ECSWorld::EntityCommandBuffer& commands);
} // namespace gts::rendering
