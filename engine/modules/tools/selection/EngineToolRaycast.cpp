#include "EngineToolRaycast.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <variant>
#include "PhysicsRaycast.h"
#include "ActiveCameraViewStateComponent.h"
#include "BoundsComponent.h"
#include "ColliderComponent.h"
#include "DebugDrawSettingsComponent.h"
#include "TransformComponent.h"
#include "GlmConfig.h"
#include "ECSWorld.h"
#include "EngineToolSelectionHelpers.h"
#include "HierarchyComponent.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    std::optional<EngineToolPickRay>
    buildToolPickRay(const ActiveCameraViewStateComponent& camera, float pointerX, float pointerY)
    {
        const glm::mat4 invViewProj = glm::inverse(camera.viewProjMatrix);
        const float     ndcX        = pointerX * 2.0f - 1.0f;
        const float     ndcY        = pointerY * 2.0f - 1.0f;

        glm::vec4 nearPoint = invViewProj * glm::vec4(ndcX, ndcY, 0.0f, 1.0f);
        glm::vec4 farPoint  = invViewProj * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
        if (std::abs(nearPoint.w) <= 0.00001f || std::abs(farPoint.w) <= 0.00001f)
            return std::nullopt;

        nearPoint /= nearPoint.w;
        farPoint /= farPoint.w;

        const glm::vec3 direction = glm::vec3(farPoint - nearPoint);
        const float     length    = glm::length(direction);
        if (length <= 0.00001f)
            return std::nullopt;

        return EngineToolPickRay{glm::vec3(nearPoint), direction / length};
    }

    std::optional<EngineToolHit> pickToolEntity(ECSWorld& world, const EngineToolPickRay& ray, Entity preferredRoot)
    {
        std::optional<EngineToolHit> hit;
        bool                         inDocument = false;
        const auto                   consider   = [&](Entity entity, std::optional<float> distance, bool volume)
        {
            if (isToolInternalEntity(world, entity) || !entitySelectable(world, entity))
                return;

            if (!distance || *distance < 0.0001f)
                return;

            // Large host bounds can enclose an entire room. Prefer objects being edited.
            Entity selection = entity;
            bool   authored  = false;
            if (preferredRoot != INVALID_ENTITY)
            {
                for (Entity current = entity; world.hasComponent<HierarchyComponent>(current);)
                {
                    current = world.getComponent<HierarchyComponent>(current).parent;
                    if (world.hasComponent<ToolPrefabInstanceComponent>(current))
                        selection = current;
                    if (current == preferredRoot)
                    {
                        authored = true;
                        break;
                    }
                }
            }
            if ((volume || inDocument) && !authored)
                return;
            if (hit && authored == inDocument && *distance >= hit->distance)
                return;
            hit        = EngineToolHit{entity, selection, *distance};
            inDocument = authored;
        };
        const auto boundsEntry = [&](const glm::mat4& matrix, const BoundsComponent& bounds)
        {
            const auto      inverse = glm::inverse(matrix);
            const glm::vec3 origin(inverse * glm::vec4(ray.origin, 1));
            const glm::vec3 direction(inverse * glm::vec4(ray.direction, 0));
            return physics::rayBoundsEntry(origin, direction, bounds.min, bounds.max);
        };
        world.forEachNonstructural<const WorldTransformComponent, const BoundsComponent>(
            [&](Entity entity, const WorldTransformComponent& transform, const BoundsComponent& bounds)
            {
                consider(entity, boundsEntry(transform.matrix, bounds), false);
            });

        // Volume guides are pickable in the active document, never a floor for placing new objects.
        if (preferredRoot == INVALID_ENTITY || !world.hasAny<debugdraw::DebugDrawSettingsComponent>())
            return hit;
        const auto& settings = world.getSingleton<debugdraw::DebugDrawSettingsComponent>();
        if (settings.enabled && settings.showColliders)
        {
            world.forEachNonstructural<const WorldTransformComponent, const ColliderComponent>(
                [&](Entity entity, const WorldTransformComponent& transform, const ColliderComponent& colliders)
                {
                    for (const auto& shape : colliders.shapes)
                    {
                        if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                        {
                            const auto surface = physics::raycastTriangleMesh(
                                shape, transform.matrix, ray.origin, ray.direction, std::numeric_limits<float>::max());
                            if (surface)
                                consider(entity, surface->distance, true);
                        }
                        else if (!world.hasComponent<BoundsComponent>(entity))
                        {
                            consider(entity,
                                     boundsEntry(transform.matrix * shape.localBoundsTransform().getModelMatrix(), {}),
                                     true);
                        }
                    }
                });
        }
        return hit;
    }

    float distanceRayToSegment(const EngineToolPickRay& ray,
                               const glm::vec3&         segmentStart,
                               const glm::vec3&         segmentEnd,
                               float&                   outRayT,
                               float&                   outSegmentT)
    {
        const glm::vec3 u           = ray.direction;
        const glm::vec3 v           = segmentEnd - segmentStart;
        const glm::vec3 w           = ray.origin - segmentStart;
        const float     a           = glm::dot(u, u);
        const float     b           = glm::dot(u, v);
        const float     c           = glm::dot(v, v);
        const float     d           = glm::dot(u, w);
        const float     e           = glm::dot(v, w);
        const float     denominator = a * c - b * b;

        float rayT     = 0.0f;
        float segmentT = 0.0f;
        if (denominator > 0.00001f)
            rayT = std::max(0.0f, (b * e - c * d) / denominator);

        if (c > 0.00001f)
            segmentT = std::clamp((b * rayT + e) / c, 0.0f, 1.0f);

        if (denominator > 0.00001f)
            rayT = std::max(0.0f, (b * segmentT - d) / a);

        const glm::vec3 closestRay     = ray.origin + u * rayT;
        const glm::vec3 closestSegment = segmentStart + v * segmentT;
        outRayT                        = rayT;
        outSegmentT                    = segmentT;
        return glm::length(closestRay - closestSegment);
    }

    std::optional<glm::vec3>
    intersectRayPlane(const EngineToolPickRay& ray, const glm::vec3& planePoint, const glm::vec3& planeNormal)
    {
        const float denominator = glm::dot(ray.direction, planeNormal);
        if (std::abs(denominator) <= 0.00001f)
            return std::nullopt;

        const float t = glm::dot(planePoint - ray.origin, planeNormal) / denominator;
        if (t < 0.0f)
            return std::nullopt;

        return ray.origin + ray.direction * t;
    }
} // namespace gts::tools
