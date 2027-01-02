#include "SliceRay.h"
#include "WorldEditorSession.h"
#include "DynamicMeshComponent.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include "ActiveCameraViewStateComponent.h"
#include "ColliderComponent.h"
#include "DebugDrawPrimitives.h"
#include "DebugDrawBatchPrimitives.h"
#include "HiddenVisualComponent.h"
#include "KinematicWalkerComponent.h"
#include "ECSWorld.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolStateComponent.h"
#include "HierarchyComponent.h"
#include "PhysicsRaycast.h"
#include "TransformHierarchyHelpers.h"

namespace gts::tools
{
    void WorldEditorSession::finishStroke(ECSWorld& world)
    {
        if (!stroke)
            return;
        auto& edit = std::get<SourceEdit>(stroke->change);
        if (const auto* node = findNode(world, strokeEntity);
            node && std::get<scene::Terrain>(edit.before) != std::get<scene::Terrain>(node->source))
        {
            edit.after = node->source;
            record(std::move(*stroke));
        }
        stroke.reset();
        lastStamp.reset();
        strokeEntity = INVALID_ENTITY;
    }

    void WorldEditorSession::updateBrush(ECSWorld& world, EngineToolStateComponent& state)
    {
        auto&      capture = world.getSingleton<EngineToolInputCaptureComponent>();
        const auto entity  = state.selectedEntity;
        if (!capture.primaryDown || capture.primaryReleased || entity != strokeEntity)
            finishStroke(world);
        if (!showSlopes)
            slopes.reset();
        if ((!showSlopes && brush.tool == scene::TerrainTool::Off) || !world.hasAny<ActiveCameraViewStateComponent>())
            return;
        auto* node  = findNode(world, entity);
        auto* patch = node ? std::get_if<scene::Terrain>(&node->source) : nullptr;
        if (!patch || world.hasComponent<rendering::HiddenVisualComponent>(entity))
        {
            slopes.reset();
            return;
        }
        const auto  matrix = transform::resolvedWorldMatrix(world, entity);
        const auto& shape  = world.getComponent<ColliderComponent>(entity).shapes.front();
        if (showSlopes)
        {
            // Paint preserves collider identity. A sculpt, resample or undo replaces it.
            const auto& surface = std::get<physics::TriangleMesh>(shape.geometry);
            if (!slopes || slopes->surface != surface || slopes->transform != matrix)
            {
                slopes            = SlopeOverlay{surface, matrix, {}};
                const auto& mesh  = world.getComponent<DynamicMeshComponent>(entity);
                const float limit = std::cos(KinematicWalkerComponent{}.maxSlope);
                const auto  point = [&](size_t i)
                {
                    return glm::vec3(matrix * glm::vec4(mesh.vertices[mesh.indices[i]].pos, 1)) +
                           glm::vec3(0, 0.008f, 0);
                };
                for (size_t i = 0; i < mesh.indices.size(); i += 3)
                {
                    const auto a = point(i), b = point(i + 1), c = point(i + 2);
                    const auto normal = glm::normalize(glm::cross(b - a, c - a));
                    if (std::abs(normal.y) >= limit)
                        continue;
                    slopes->steep.push_back({a, b, c});
                }
            }
            auto& queue = debugdraw::ensureQueue(world);
            for (const auto& [a, b, c] : slopes->steep)
            {
                debugdraw::line(queue, a, b, debugdraw::DebugDrawColor::Orange, 0.009f);
                debugdraw::line(queue, b, c, debugdraw::DebugDrawColor::Orange, 0.009f);
                debugdraw::line(queue, c, a, debugdraw::DebugDrawColor::Orange, 0.009f);
            }
        }
        if (brush.tool == scene::TerrainTool::Off)
            return;
        capture.worldConsumed = true;
        const auto& camera    = world.getSingleton<ActiveCameraViewStateComponent>();
        if (!camera.valid || !capture.pointerOverViewport || capture.pointerOverToolUi || capture.toolUiPressed ||
            capture.orbitDown || capture.panDown)
        {
            lastStamp.reset();
            return;
        }
        const auto ray = buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY);
        if (!ray)
            return;
        const auto range = visibleDistances(world, *ray);
        if (!range)
            return;
        const auto hit = physics::raycastTriangleMesh(
            shape, matrix, ray->origin + range->x * ray->direction, ray->direction, range->y - range->x);
        if (!hit)
        {
            lastStamp.reset();
            return;
        }
        const auto      local = glm::inverse(matrix) * glm::vec4(glm::vec3(hit->point), 1);
        const glm::vec2 centre{local.x, local.z};
        if (capture.primaryPressed && !stroke)
        {
            stroke.emplace();
            findNode(world, entity, &stroke->path);
            stroke->change = SourceEdit{*patch, {}};
            strokeEntity   = entity;
        }

        if (stroke && (!lastStamp || capture.pointerDeltaX != 0 || capture.pointerDeltaY != 0))
        {
            bool changed = false;
            if (!lastStamp)
            {
                lastStamp = centre;
                changed   = patch->stamp(centre, brush);
            }
            else
            {
                // Use distance along the drag so densely sampled mouse input does not deepen a stroke.
                const float spacing = brush.radius * 0.25f;
                const auto  delta   = centre - *lastStamp;
                const float length  = glm::length(delta);
                const int   steps   = static_cast<int>(length / spacing);
                for (int i = 1; i <= steps; ++i)
                    changed |= patch->stamp(*lastStamp + delta * (i * spacing / length), brush);
                if (steps)
                    *lastStamp += delta * (steps * spacing / length);
            }
            if (changed)
                patch->apply(world, entity, world.getComponent<HierarchyComponent>(entity).parent);
        }
        glm::vec3 previous;
        for (int i = 0; i <= 48; ++i)
        {
            const float     angle = glm::two_pi<float>() * i / 48;
            const auto      p     = glm::clamp(centre + brush.radius * glm::vec2(std::cos(angle), std::sin(angle)),
                                               -patch->size * 0.5f,
                                               patch->size * 0.5f);
            const glm::vec3 point(matrix * glm::vec4(p.x, patch->heightAt(p) + 0.012f, p.y, 1));
            if (i)
                debugdraw::line(world, previous, point, debugdraw::DebugDrawColor::Cyan, 0.008f);
            previous = point;
        }
    }
} // namespace gts::tools
