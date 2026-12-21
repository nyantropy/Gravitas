#pragma once

#include "MaterialRuntime.h"
#include "MaterialGpuState.h"

namespace gts::rendering
{
    // Rendering/model implementation and engine fixtures only; not an authoring API.
    class MaterialRuntimeAccess
    {
        public:
        static MaterialSyncResult      synchronizeGpuState(MaterialRuntime&       runtime,
                                                           MaterialInstanceHandle requestedHandle,
                                                           IResourceProvider*     resources);
        static const MaterialGpuState* getGpuState(const MaterialRuntime& runtime, MaterialInstanceHandle handle);
        static uint64_t                gpuRevision(const MaterialRuntime& runtime);
        static void                    queueMaterialSync(MaterialRuntime& runtime, MaterialInstanceHandle handle);
        static std::vector<MaterialInstanceHandle> takeQueuedMaterialSyncs(MaterialRuntime& runtime);
        static bool materialNeedsGpuSync(const MaterialRuntime& runtime, MaterialInstanceHandle requestedHandle);
    };
} // namespace gts::rendering
