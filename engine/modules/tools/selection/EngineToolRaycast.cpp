#include "SliceRay.h"
#include "ProceduralPreview.h"
#include "water/Water.h"
#include "DynamicMeshComponent.h"
#include <gtx/intersect.hpp>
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
#include "HiddenVisualComponent.h"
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

    std::optional<ToolPickTarget>
    resolveToolPick(const ECSWorld& world, Entity entity, Entity preferredRoot, Entity exclude)
    {
        if (world.hasComponent<rendering::HiddenVisualComponent>(entity) || entity == exclude ||
            isToolInternalEntity(world, entity) || !entitySelectable(world, entity))
            return std::nullopt;

        // Large host bounds can enclose an entire room. Prefer objects being edited.
        Entity selection = entity;
        bool   authored  = false;
        // A representation can have its own pickable model and collider children.
        for (Entity current = entity; current != INVALID_ENTITY; current = parentOf(world, current))
        {
            const auto target = selectionProxyTarget(world, current);
            if (target != INVALID_ENTITY)
            {
                if (target == exclude || !entitySelectable(world, target) || isToolInternalEntity(world, target))
                    return std::nullopt;
                selection = target;
                break;
            }
        }
        if (preferredRoot != INVALID_ENTITY || exclude != INVALID_ENTITY)
        {
            for (Entity current = selection; world.hasComponent<HierarchyComponent>(current);)
            {
                current = world.getComponent<HierarchyComponent>(current).parent;
                if (current == exclude && exclude != INVALID_ENTITY)
                    return std::nullopt;
                if (isLinkedPrefab(world, current))
                    selection = current;
                if (preferredRoot != INVALID_ENTITY && current == preferredRoot)
                {
                    authored = true;
                    break;
                }
            }
        }
        return ToolPickTarget{selection, authored};
    }

    namespace
    {
        std::optional<EngineToolHit> meshHit(const DynamicMeshComponent& mesh,
                                             Entity                      entity,
                                             const glm::mat4&            inverse,
                                             const EngineToolPickRay&    ray,
                                             glm::vec2                   range,
                                             bool                        doubleSided)
        {
            const auto                   eye       = glm::vec3(inverse * glm::vec4(ray.origin, 1));
            const auto                   direction = glm::vec3(inverse * glm::vec4(ray.direction, 0));
            std::optional<EngineToolHit> result;
            for (size_t i = 0; i < mesh.indices.size(); i += 3)
            {
                const auto a = mesh.vertices[mesh.indices[i]].pos;
                const auto b = mesh.vertices[mesh.indices[i + 1]].pos;
                const auto c = mesh.vertices[mesh.indices[i + 2]].pos;
                glm::vec2  uv;
                float      distance;
                if (glm::intersectRayTriangle(eye, direction, a, b, c, uv, distance) && distance >= range.x &&
                    distance <= range.y && distance > .0001f)
                {
                    const auto normal = glm::normalize(glm::transpose(glm::mat3(inverse)) * glm::cross(b - a, c - a));
                    if (!doubleSided && glm::dot(normal, ray.direction) >= 0)
                        continue;
                    range.y = distance;
                    result  = EngineToolHit{entity, entity, distance, normal};
                }
            }
            return result;
        }
    } // namespace

    std::optional<float> proceduralDistance(ECSWorld& world, const EngineToolPickRay& ray, float limit)
    {
        auto range = visibleDistances(world, ray);
        if (!range)
            return std::nullopt;
        range->y = std::min(range->y, limit);
        std::optional<float> nearest;
        world.forEachNonstructural<const ProceduralPreviewComponent,
                                   const WorldTransformComponent,
                                   const BoundsComponent>(
            [&](Entity entity, const auto&, const auto& transform, const auto& bounds)
            {
                const auto inverse   = glm::inverse(transform.matrix);
                const auto origin    = glm::vec3(inverse * glm::vec4(ray.origin + range->x * ray.direction, 1));
                const auto direction = glm::vec3(inverse * glm::vec4(ray.direction, 0));
                const auto entry     = physics::rayBoundsEntry(origin, direction, bounds.min, bounds.max);
                if (!entry || *entry + range->x > range->y)
                    return;
                if (auto hit =
                        meshHit(world.getComponent<DynamicMeshComponent>(entity), entity, inverse, ray, *range, false))
                {
                    nearest  = hit->distance;
                    range->y = *nearest;
                }
            });
        return nearest;
    }

    std::optional<EngineToolHit>
    pickToolEntity(ECSWorld& world, const EngineToolPickRay& ray, Entity preferredRoot, Entity exclude)
    {
        const auto range = visibleDistances(world, ray);
        if (!range)
            return std::nullopt;
        std::optional<EngineToolHit> hit;
        bool                         inDocument = false;
        const auto consider = [&](Entity entity, std::optional<float> distance, bool volume, glm::vec3 normal)
        {
            if (!distance || *distance < 0.0001f || *distance < range->x || *distance > range->y)
                return;
            const auto target = resolveToolPick(world, entity, preferredRoot, exclude);
            if (!target)
                return;
            const auto [selection, authored] = *target;
            if ((volume || inDocument) && !authored)
                return;
            if (hit && authored == inDocument && *distance >= hit->distance)
                return;
            hit        = EngineToolHit{entity, selection, *distance, normal};
            inDocument = authored;
        };
        const auto boundsEntry = [&](const glm::mat4& inverse, const BoundsComponent& bounds)
        {
            const glm::vec3 origin(inverse * glm::vec4(ray.origin, 1));
            const glm::vec3 direction(inverse * glm::vec4(ray.direction, 0));
            return physics::rayBoundsEntry(origin, direction, bounds.min, bounds.max);
        };
        world.forEachNonstructural<const WorldTransformComponent, const BoundsComponent>(
            [&](Entity entity, const WorldTransformComponent& transform, const BoundsComponent& bounds)
            {
                // Enclose even off-centre bounds about the transform origin. This cheap
                // world-space test includes shear and avoids inverting most transforms.
                const auto&     matrix = transform.matrix;
                const auto      extent = glm::max(glm::abs(bounds.min), glm::abs(bounds.max));
                const auto      radius = glm::abs(glm::vec3(matrix[0])) * extent.x +
                                         glm::abs(glm::vec3(matrix[1])) * extent.y +
                                         glm::abs(glm::vec3(matrix[2])) * extent.z;
                const glm::vec3 centre(matrix[3]);
                if (!physics::rayBoundsEntry(ray.origin, ray.direction, centre - radius, centre + radius))
                    return;

                if (world.hasComponent<ColliderComponent>(entity))
                    for (const auto& shape : world.getComponent<ColliderComponent>(entity).shapes)
                        if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                            return;
                const auto inverse  = glm::inverse(matrix);
                const auto distance = boundsEntry(inverse, bounds);
                if (!distance)
                    return;
                if (world.hasComponent<scene::WaterVisualComponent>(entity))
                {
                    const auto owner = world.getComponent<scene::WaterVisualComponent>(entity).owner;
                    if (owner == exclude)
                        return;
                    if (const auto water = meshHit(
                            world.getComponent<DynamicMeshComponent>(entity), owner, inverse, ray, *range, true))
                        consider(owner, water->distance, false, water->normal);
                    return;
                }
                const glm::vec3 local(inverse *
                                      glm::vec4(ray.origin + ray.direction * static_cast<float>(*distance), 1));
                const auto      offsets = local - (bounds.min + bounds.max) * 0.5f;
                const auto      gaps    = glm::abs(glm::abs(offsets) - (bounds.max - bounds.min) * 0.5f);
                int             axis    = gaps.x < gaps.y ? 0 : 1;
                if (gaps.z < gaps[axis])
                    axis = 2;
                glm::vec3 normal(0);
                normal[axis] = offsets[axis] < 0 ? -1 : 1;
                consider(entity, distance, false, glm::normalize(glm::transpose(glm::mat3(inverse)) * normal));
            });

        // Volume guides are pickable in the active document, never a floor for placing new objects.
        const auto* settings = world.hasAny<debugdraw::DebugDrawSettingsComponent>()
                                   ? &world.getSingleton<debugdraw::DebugDrawSettingsComponent>()
                                   : nullptr;
        const bool  guides =
            preferredRoot != INVALID_ENTITY && exclude == INVALID_ENTITY && settings && settings->enabled;
        world.forEachNonstructural<const WorldTransformComponent, const ColliderComponent>(
            [&](Entity entity, const WorldTransformComponent& transform, const ColliderComponent& colliders)
            {
                for (const auto& shape : colliders.shapes)
                {
                    if (std::holds_alternative<physics::TriangleMesh>(shape.geometry))
                    {
                        const auto surface = physics::raycastTriangleMesh(shape,
                                                                          transform.matrix,
                                                                          ray.origin + range->x * ray.direction,
                                                                          ray.direction,
                                                                          range->y - range->x);
                        if (surface)
                            consider(entity, range->x + surface->distance, false, surface->normal);
                    }
                    else if (guides && !world.hasComponent<BoundsComponent>(entity) &&
                             settings->colliderFilter(world, entity).shows(shape))
                    {
                        consider(
                            entity,
                            boundsEntry(glm::inverse(transform.matrix * shape.localBoundsTransform().getModelMatrix()),
                                        {}),
                            true,
                            {});
                    }
                }
            });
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
