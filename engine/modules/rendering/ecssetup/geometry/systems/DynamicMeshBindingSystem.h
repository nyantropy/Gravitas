#pragma once

#include "RenderingControllerContext.h"
#include <chrono>
#include <cstdint>

#include "ECSControllerSystem.h"
#include "GeometryBindingLifecycle.h"
#include "DynamicMeshComponent.h"
#include "MeshBindingLifecycle.h"

class DynamicMeshBindingSystem : public ECSControllerSystem
{
    public:
    struct Metrics
    {
        uint32_t queuedMeshes             = 0;
        uint32_t candidateEntities        = 0;
        uint32_t missingComponents        = 0;
        uint32_t unchangedMeshesSkipped   = 0;
        uint32_t failedVersionsSkipped    = 0;
        uint32_t changedMeshesProcessed   = 0;
        uint32_t invalidMeshes            = 0;
        uint32_t gpuMeshAllocations       = 0;
        uint32_t gpuMeshReallocations     = 0;
        uint32_t inPlaceGpuUpdates        = 0;
        uint32_t meshResourcesRecreated   = 0;
        uint32_t renderablesInvalidated   = 0;
        uint32_t boundsRecomputed         = 0;
        uint32_t normalsGenerated         = 0;
        uint32_t tangentsGenerated        = 0;
        uint64_t verticesProcessed        = 0;
        uint64_t indicesProcessed         = 0;
        uint64_t cpuBytesCopied           = 0;
        uint64_t vertexBytesUploaded      = 0;
        uint64_t indexBytesUploaded       = 0;
        uint64_t vertexBytesAllocated     = 0;
        uint64_t indexBytesAllocated      = 0;
        float    cpuTimeMs                = 0.0f;
        float    candidateDiscoveryCpuMs  = 0.0f;
        float    versionCheckCpuMs        = 0.0f;
        float    validationCpuMs          = 0.0f;
        float    geometryPreparationCpuMs = 0.0f;
        float    normalTangentCpuMs       = 0.0f;
        float    boundsCpuMs              = 0.0f;
        float    temporaryCopyCpuMs       = 0.0f;
        float    resourceAllocationCpuMs  = 0.0f;
        float    vertexUploadCpuMs        = 0.0f;
        float    indexUploadCpuMs         = 0.0f;
        float    resourceUploadCpuMs      = 0.0f;
        float    publicationCpuMs         = 0.0f;
        float    invalidationCpuMs        = 0.0f;
        float    cleanupCpuMs             = 0.0f;
    };

    static void setDetailedMetricsEnabled(bool enabled);

    static Metrics getLastMetrics();

    void update(const EcsControllerContext& ctx) override;

    private:
    static Metrics& lastMetricsStorage();

    static bool detailedMetricsEnabled;
};
