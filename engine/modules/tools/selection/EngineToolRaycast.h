#pragma once
#include <optional>
#include "GlmConfig.h"
#include "Entity.h"
class ECSWorld;
struct ActiveCameraViewStateComponent;

namespace gts::tools
{
    struct EngineToolPickRay
    {
        glm::vec3 origin{0.0f};
        glm::vec3 direction{0.0f, 0.0f, -1.0f};
    };

    struct ToolPickTarget
    {
        Entity selection;
        bool   authored;
    };

    std::optional<ToolPickTarget>
    resolveToolPick(const ECSWorld& world, Entity entity, Entity preferredRoot, Entity exclude = INVALID_ENTITY);

    struct EngineToolHit
    {
        Entity    entity;
        Entity    selection;
        float     distance;
        glm::vec3 normal{0, 1, 0};
    };

    std::optional<float> proceduralDistance(ECSWorld& world, const EngineToolPickRay& ray, float limit);

    std::optional<EngineToolHit> pickToolEntity(ECSWorld&                world,
                                                const EngineToolPickRay& ray,
                                                Entity                   preferredRoot = INVALID_ENTITY,
                                                Entity                   exclude       = INVALID_ENTITY);

    std::optional<EngineToolPickRay>
    buildToolPickRay(const ActiveCameraViewStateComponent& camera, float pointerX, float pointerY);

    float distanceRayToSegment(const EngineToolPickRay& ray,
                               const glm::vec3&         segmentStart,
                               const glm::vec3&         segmentEnd,
                               float&                   outRayT,
                               float&                   outSegmentT);

    std::optional<glm::vec3>
    intersectRayPlane(const EngineToolPickRay& ray, const glm::vec3& planePoint, const glm::vec3& planeNormal);
} // namespace gts::tools
