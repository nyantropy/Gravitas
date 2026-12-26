#pragma once
#include <optional>
#include "GlmConfig.h"
#include "Entity.h"
class ECSWorld;
struct ActiveCameraViewStateComponent;
struct BoundsComponent;

namespace gts::tools
{
    struct EngineToolPickRay
    {
        glm::vec3 origin{0.0f};
        glm::vec3 direction{0.0f, 0.0f, -1.0f};
    };

    struct EngineToolHit
    {
        Entity entity;
        Entity selection;
        float  distance;
    };

    std::optional<EngineToolHit>
    pickToolEntity(ECSWorld& world, const EngineToolPickRay& ray, Entity preferredRoot = INVALID_ENTITY);

    std::optional<EngineToolPickRay>
    buildToolPickRay(const ActiveCameraViewStateComponent& camera, float pointerX, float pointerY);

    std::optional<float> intersectLocalBounds(const EngineToolPickRay& worldRay,
                                              const glm::mat4&         worldMatrix,
                                              const BoundsComponent&   bounds);

    float distanceRayToSegment(const EngineToolPickRay& ray,
                               const glm::vec3&         segmentStart,
                               const glm::vec3&         segmentEnd,
                               float&                   outRayT,
                               float&                   outSegmentT);

    std::optional<glm::vec3>
    intersectRayPlane(const EngineToolPickRay& ray, const glm::vec3& planePoint, const glm::vec3& planeNormal);
} // namespace gts::tools
