#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <map>
#include <vector>

#include "MaterialTypes.h"

class ECSWorld;
class IResourceProvider;
struct MaterialGpuState;
struct MaterialSyncResult;
struct MaterialTextureCacheState;

namespace gts::rendering
{
    class MaterialRuntimeAccess;
    class MaterialRuntime
    {
        public:
        MaterialRuntime();
        ~MaterialRuntime();

        MaterialRuntime(const MaterialRuntime&)                    = delete;
        MaterialRuntime&         operator=(const MaterialRuntime&) = delete;
        std::weak_ptr<const int> lifetimeToken() const;

        // CPU presentation snapshot using the same semantic description as GPU synchronization.
        MaterialFrameState frameState(MaterialInstanceHandle handle) const;

        MaterialDefinitionHandle surfaceDefinition(MaterialShaderFamily family) const;

        MaterialDefinitionHandle createDefinition(const MaterialDefinition& definition);

        bool destroyDefinition(MaterialDefinitionHandle handle);

        MaterialInstanceHandle createInstance(const MaterialInstance& instance);

        MaterialInstanceHandle sharedMaterial(const std::string& id, bool unlit = false);
        MaterialInstanceHandle cloneInstance(MaterialInstanceHandle source);

        bool destroyInstance(MaterialInstanceHandle handle);

        const MaterialDefinition* getDefinition(MaterialDefinitionHandle handle) const;

        const MaterialInstance* getInstance(MaterialInstanceHandle handle) const;

        bool isInstanceAlive(MaterialInstanceHandle handle) const;

        bool setInstance(MaterialInstanceHandle handle, const MaterialInstance& next);

        bool modifyInstance(MaterialInstanceHandle handle, const std::function<bool(MaterialInstance&)>& modify);

        MaterialInstanceHandle defaultMaterial() const;

        MaterialInstanceHandle vertexColorOnlyMaterial() const;

        MaterialInstanceHandle resolveInstanceHandle(MaterialInstanceHandle handle) const;

        private:
        friend class MaterialRuntimeAccess;

        MaterialSyncResult synchronizeGpuState(MaterialInstanceHandle requestedHandle, IResourceProvider* resources);

        const MaterialGpuState* getGpuState(MaterialInstanceHandle handle) const;

        void queueMaterialSync(MaterialInstanceHandle handle);

        std::vector<MaterialInstanceHandle> takeQueuedMaterialSyncs();

        bool materialNeedsGpuSync(MaterialInstanceHandle requestedHandle) const;

        std::map<std::pair<std::string, bool>, MaterialInstanceHandle> sharedMaterials;
        std::shared_ptr<const int>                                     lifetime;
        MaterialGpuState describeInstance(MaterialInstanceHandle handle, const MaterialTextureIds& textureIDs) const;

        struct DefinitionSlot
        {
            MaterialDefinition definition;
            uint32_t           generation = 1;
            bool               alive      = false;
            bool               builtIn    = false;
        };

        struct InstanceSlot
        {
            MaterialInstance instance;
            uint32_t         generation = 1;
            bool             alive      = false;
            bool             builtIn    = false;
        };

        std::vector<DefinitionSlot> definitions;
        std::vector<InstanceSlot>   instances;
        struct GpuCache;
        std::unique_ptr<GpuCache>                  gpuCache;
        uint64_t                                   gpuRevision = 0;
        std::vector<MaterialInstanceHandle>        queuedMaterials;
        std::unordered_set<MaterialInstanceHandle> queuedMaterialSet;
        MaterialDefinitionHandle                   defaultDefinitionHandle;
        MaterialDefinitionHandle                   unlitDefinitionHandle;
        MaterialDefinitionHandle                   waterDefinitionHandle;
        MaterialInstanceHandle                     defaultMaterialHandle;
        MaterialInstanceHandle                     vertexColorOnlyMaterialHandle;

        MaterialInstanceHandle createInstanceInternal(MaterialInstance instance, bool builtIn);

        void        commitInstance(MaterialInstanceHandle handle, MaterialInstance& instance, uint64_t previousVersion);
        static void sanitizeMaterialInstance(MaterialInstance& instance);

        const DefinitionSlot* findDefinitionSlot(MaterialDefinitionHandle handle) const;

        InstanceSlot* findInstanceSlot(MaterialInstanceHandle handle);

        const InstanceSlot* findInstanceSlot(MaterialInstanceHandle handle) const;

        static const MaterialTextureBinding& textureBindingForRole(const MaterialInstance& instance,
                                                                   MaterialTextureRole     role);

        static texture_id_type textureIdForRole(const MaterialTextureIds& textures, MaterialTextureRole role);

        static std::string assetPathForRole(const MaterialInstance& instance, MaterialTextureRole role);

        static MaterialTextureCacheState makeTextureCacheState(const MaterialInstance& instance);

        texture_id_type resolveTexture(MaterialTextureRole              role,
                                       const MaterialInstance&          instance,
                                       const MaterialGpuState&          currentState,
                                       const MaterialTextureCacheState& desiredCache,
                                       IResourceProvider*               resources) const;
    };

    MaterialRuntime& materialRuntime(ECSWorld& world);
} // namespace gts::rendering
