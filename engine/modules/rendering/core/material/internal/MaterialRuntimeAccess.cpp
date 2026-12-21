#include "MaterialRuntimeAccess.h"

namespace gts::rendering
{
    MaterialSyncResult MaterialRuntimeAccess::synchronizeGpuState(MaterialRuntime&       runtime,
                                                                  MaterialInstanceHandle requestedHandle,
                                                                  IResourceProvider*     resources)
    {
        return runtime.synchronizeGpuState(requestedHandle, resources);
    }

    const MaterialGpuState* MaterialRuntimeAccess::getGpuState(const MaterialRuntime& runtime,
                                                               MaterialInstanceHandle handle)
    {
        return runtime.getGpuState(handle);
    }

    uint64_t MaterialRuntimeAccess::gpuRevision(const MaterialRuntime& runtime)
    {
        return runtime.gpuRevision;
    }

    void MaterialRuntimeAccess::queueMaterialSync(MaterialRuntime& runtime, MaterialInstanceHandle handle)
    {
        runtime.queueMaterialSync(handle);
    }

    std::vector<MaterialInstanceHandle> MaterialRuntimeAccess::takeQueuedMaterialSyncs(MaterialRuntime& runtime)
    {
        return runtime.takeQueuedMaterialSyncs();
    }

    bool MaterialRuntimeAccess::materialNeedsGpuSync(const MaterialRuntime& runtime,
                                                     MaterialInstanceHandle requestedHandle)
    {
        return runtime.materialNeedsGpuSync(requestedHandle);
    }

} // namespace gts::rendering
