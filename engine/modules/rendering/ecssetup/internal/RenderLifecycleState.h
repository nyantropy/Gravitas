#pragma once

#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Entity.h"
#include "MaterialTypes.h"

class ECSWorld;

namespace gts::rendering
{
    struct CameraBindingLifecycleState
    {
        std::unordered_set<EntityId> refreshEntities;
        std::unordered_set<EntityId> cleanupEntities;
    };

    struct GeometryBindingLifecycleState
    {
        struct MaterialBindingMetrics
        {
            uint32_t queuedMaterials       = 0;
            uint32_t synchronizedMaterials = 0;
            uint32_t userInvalidations     = 0;
            uint32_t fallbackSubstitutions = 0;
            uint32_t referenceAdds         = 0;
            uint32_t referenceRemoves      = 0;
            uint32_t fullMaterialScans     = 0;
        };

        struct MaterialUserIndex
        {
            std::unordered_map<MaterialInstanceHandle, std::unordered_set<EntityId>> usersByMaterial;
            std::unordered_map<EntityId, MaterialInstanceHandle>                     materialByEntity;
        };

        std::unordered_set<EntityId> staticMeshRefreshEntities;
        std::unordered_set<EntityId> quadMeshRefreshEntities;
        std::unordered_set<EntityId> dynamicMeshRefreshEntities;
        std::unordered_set<EntityId> materialRefreshEntities;
        std::unordered_set<EntityId> renderObjectRefreshEntities;
        std::unordered_set<EntityId> cleanupEntities;
        std::vector<EntityId>        renderTransformSyncEntities;
        std::vector<uint8_t>         renderTransformSyncFlags;
        uint32_t                     renderTransformSyncQueueAttempts       = 0;
        uint32_t                     renderTransformSyncQueueDeduplications = 0;
        MaterialUserIndex            materialUserIndex;
        MaterialBindingMetrics       materialMetrics;
    };
    using MaterialBindingMetrics = GeometryBindingLifecycleState::MaterialBindingMetrics;

    struct RenderInvalidationState
    {
        std::vector<EntityId> snapshotDirtyEntities;
        std::vector<uint8_t>  snapshotDirtyFlags;
    };

    CameraBindingLifecycleState&   cameraBindingLifecycleState(ECSWorld& world);
    GeometryBindingLifecycleState& geometryBindingLifecycleState(ECSWorld& world);
    RenderInvalidationState&       renderInvalidationState(ECSWorld& world);
} // namespace gts::rendering
