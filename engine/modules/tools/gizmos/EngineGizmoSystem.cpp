#include "EngineGizmoSystem.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include "ActiveCameraViewStateComponent.h"
#include "DebugDrawPrimitives.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineGizmoStateComponent.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformHierarchyHelpers.h"
#include "HierarchyComponent.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"
#include <gtx/euler_angles.hpp>

namespace gts::tools
{
    namespace
    {
        constexpr std::array handleAxes{EngineGizmoAxis::X, EngineGizmoAxis::Y, EngineGizmoAxis::Z};

        template <typename Visit>
        void
        visitHandle(const EngineGizmoStateComponent& gizmo, const glm::vec3& origin, const glm::vec3& axis, Visit visit)
        {
            const glm::vec3 reference = std::abs(axis.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
            const glm::vec3 u         = glm::normalize(glm::cross(axis, reference));
            const glm::vec3 v         = glm::cross(axis, u);
            if (gizmo.mode == EngineGizmoMode::Rotate)
            {
                constexpr int segments = 48;
                glm::vec3     previous = origin + u * gizmo.handleLength;
                for (int i = 1; i <= segments; ++i)
                {
                    const float     angle = glm::two_pi<float>() * i / segments;
                    const glm::vec3 next  = origin + (u * std::cos(angle) + v * std::sin(angle)) * gizmo.handleLength;
                    visit(previous, next);
                    previous = next;
                }
                return;
            }

            const auto  tip = origin + axis * gizmo.handleLength;
            const float cap = 0.08f * gizmo.handleLength;
            visit(origin, tip);
            if (gizmo.mode == EngineGizmoMode::Scale)
            {
                visit(tip - u * cap, tip + u * cap);
                visit(tip - v * cap, tip + v * cap);
            }
        }
    } // namespace

    void EngineGizmoSystem::update(const EcsControllerContext& ctx)
    {
        auto& gizmo       = ctx.world.hasAny<EngineGizmoStateComponent>()
                                ? ctx.world.getSingleton<EngineGizmoStateComponent>()
                                : ctx.world.createSingleton<EngineGizmoStateComponent>();
        gizmo.hoveredAxis = EngineGizmoAxis::None;

        if (!ctx.world.hasAny<EngineToolStateComponent>() || !ctx.world.hasAny<EngineToolInputCaptureComponent>() ||
            !ctx.world.hasAny<ActiveCameraViewStateComponent>())
        {
            clearDrag(gizmo);
            return;
        }

        const EngineToolStateComponent&       toolState = ctx.world.getSingleton<EngineToolStateComponent>();
        EngineToolInputCaptureComponent&      capture   = ctx.world.getSingleton<EngineToolInputCaptureComponent>();
        const ActiveCameraViewStateComponent& camera    = ctx.world.getSingleton<ActiveCameraViewStateComponent>();

        if (isDragging(gizmo) && (!toolState.visible || !capture.primaryDown || capture.primaryReleased ||
                                  gizmo.activeEntity != toolState.selectedEntity))
        {
            gizmo.completedEntity = gizmo.activeEntity;
            clearDrag(gizmo);
            capture.worldConsumed = true;
        }

        if (!toolState.visible || !gizmo.enabled || !camera.valid)
        {
            clearDrag(gizmo);
            return;
        }

        if (!isValidToolEntity(toolState.selectedEntity) || isToolInternalEntity(ctx.world, toolState.selectedEntity) ||
            !ctx.world.hasComponent<TransformComponent>(toolState.selectedEntity) ||
            !ctx.world.hasComponent<WorldTransformComponent>(toolState.selectedEntity))
        {
            clearDrag(gizmo);
            return;
        }

        TransformComponent& transform = ctx.world.getComponent<TransformComponent>(toolState.selectedEntity);
        const glm::mat4& worldMatrix = ctx.world.getComponent<WorldTransformComponent>(toolState.selectedEntity).matrix;

        const auto  pivot = glm::vec4(gts::transform::worldPositionFromMatrix(worldMatrix), 1.0f);
        const float depth = (camera.viewProjMatrix * pivot).w;
        if (depth <= 0.0f)
        {
            clearDrag(gizmo);
            return;
        }
        // Keep the handles the same apparent size as the camera moves.
        gizmo.handleLength = 0.32f * depth / std::abs(camera.projMatrix[1][1]);

        if (capture.pointerOverToolUi || capture.toolUiPressed)
        {
            if (!isDragging(gizmo))
            {
                drawGizmo(ctx.world, gizmo, worldMatrix);
                return;
            }
        }

        if (!capture.pointerOverViewport && !isDragging(gizmo))
        {
            drawGizmo(ctx.world, gizmo, worldMatrix);
            return;
        }

        const std::optional<EngineToolPickRay> ray =
            buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY);
        if (!ray)
        {
            drawGizmo(ctx.world, gizmo, worldMatrix);
            return;
        }

        if (isDragging(gizmo))
        {
            capture.worldConsumed = true;
            updateDrag(ctx.world, gizmo, toolState.selectedEntity, transform, *ray);
            drawGizmo(ctx.world, gizmo, worldMatrix);
            return;
        }

        gizmo.hoveredAxis = pickAxis(gizmo, worldMatrix, *ray);
        if (gizmo.hoveredAxis != EngineGizmoAxis::None)
            capture.worldConsumed = true;

        if (capture.primaryPressed && gizmo.hoveredAxis != EngineGizmoAxis::None)
        {
            gizmo.dragStart = transform;
            beginDrag(gizmo, capture, worldMatrix, *ray, toolState.selectedEntity);
            capture.worldConsumed = true;
        }

        drawGizmo(ctx.world, gizmo, worldMatrix);
    }

    bool EngineGizmoSystem::isDragging(const EngineGizmoStateComponent& gizmo)
    {
        return gizmo.activeAxis != EngineGizmoAxis::None && gizmo.activeEntity.id != InvalidEntityId;
    }

    void EngineGizmoSystem::clearDrag(EngineGizmoStateComponent& gizmo)
    {
        gizmo.hoveredAxis  = EngineGizmoAxis::None;
        gizmo.activeAxis   = EngineGizmoAxis::None;
        gizmo.activeEntity = Entity{InvalidEntityId};
    }

    glm::vec3 EngineGizmoSystem::safeAxis(const glm::vec3& axis, const glm::vec3& fallback)
    {
        const float length = glm::length(axis);
        return length <= 0.0001f ? fallback : axis / length;
    }

    std::array<glm::vec3, 3> EngineGizmoSystem::axisDirections(const EngineGizmoStateComponent& gizmo,
                                                               const glm::mat4&                 worldMatrix)
    {
        if (gizmo.space == EngineGizmoSpace::World && gizmo.mode == EngineGizmoMode::Move)
        {
            return {glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)};
        }

        const glm::mat3 basis = glm::mat3(worldMatrix);
        return {safeAxis(basis[0], glm::vec3(1.0f, 0.0f, 0.0f)),
                safeAxis(basis[1], glm::vec3(0.0f, 1.0f, 0.0f)),
                safeAxis(basis[2], glm::vec3(0.0f, 0.0f, 1.0f))};
    }

    glm::vec3 EngineGizmoSystem::axisDirection(const EngineGizmoStateComponent& gizmo,
                                               const glm::mat4&                 worldMatrix,
                                               EngineGizmoAxis                  axis)
    {
        const auto axes = axisDirections(gizmo, worldMatrix);
        switch (axis)
        {
        case EngineGizmoAxis::X:
            return axes[0];
        case EngineGizmoAxis::Y:
            return axes[1];
        case EngineGizmoAxis::Z:
            return axes[2];
        case EngineGizmoAxis::None:
            break;
        }
        return axes[0];
    }

    gts::debugdraw::DebugDrawColor EngineGizmoSystem::axisColor(EngineGizmoAxis axis)
    {
        switch (axis)
        {
        case EngineGizmoAxis::X:
            return gts::debugdraw::DebugDrawColor::Red;
        case EngineGizmoAxis::Y:
            return gts::debugdraw::DebugDrawColor::Green;
        case EngineGizmoAxis::Z:
            return gts::debugdraw::DebugDrawColor::Blue;
        case EngineGizmoAxis::None:
            break;
        }
        return gts::debugdraw::DebugDrawColor::Yellow;
    }

    void
    EngineGizmoSystem::drawGizmo(ECSWorld& world, const EngineGizmoStateComponent& gizmo, const glm::mat4& worldMatrix)
    {
        const auto                               axes   = axisDirections(gizmo, worldMatrix);
        const glm::vec3                          origin = gts::transform::worldPositionFromMatrix(worldMatrix);

        // Project the handles closer along the same sight lines so the selected mesh
        // cannot hide its own pivot. Picking and dragging stay at the real depth.
        const auto&     camera = world.getSingleton<ActiveCameraViewStateComponent>();
        const glm::vec3 eye(glm::inverse(camera.viewMatrix)[3]);
        const float     depth     = (camera.viewProjMatrix * glm::vec4(origin, 1.0f)).w;
        const float     nearPlane = std::abs(camera.projMatrix[3][2] / camera.projMatrix[2][2]);
        const float     factor    = camera.projMatrix[2][3] == 0 ? 1.0f : std::min(1.0f, 4.0f * nearPlane / depth);
        for (size_t i = 0; i < axes.size(); ++i)
        {
            const EngineGizmoAxis axis       = handleAxes[i];
            const bool            emphasized = axis == gizmo.hoveredAxis || axis == gizmo.activeAxis;
            const auto            color      = emphasized ? gts::debugdraw::DebugDrawColor::Yellow : axisColor(axis);
            visitHandle(gizmo,
                        origin,
                        axes[i],
                        [&](const glm::vec3& a, const glm::vec3& b)
                        {
                            const float thickness = gizmo.handleLength * factor * (emphasized ? 0.055f : 0.032f);
                            gts::debugdraw::line(
                                world, glm::mix(eye, a, factor), glm::mix(eye, b, factor), color, thickness);
                        });
        }
    }

    EngineGizmoAxis EngineGizmoSystem::pickAxis(const EngineGizmoStateComponent& gizmo,
                                                const glm::mat4&                 worldMatrix,
                                                const EngineToolPickRay&         ray)
    {
        const auto      axes          = axisDirections(gizmo, worldMatrix);
        const glm::vec3 origin        = gts::transform::worldPositionFromMatrix(worldMatrix);
        const float     threshold     = gizmo.handleLength * 0.085f;

        EngineGizmoAxis                          bestAxis     = EngineGizmoAxis::None;
        float                                    bestDistance = std::numeric_limits<float>::max();

        for (size_t i = 0; i < axes.size(); ++i)
        {
            visitHandle(gizmo,
                        origin,
                        axes[i],
                        [&](const glm::vec3& a, const glm::vec3& b)
                        {
                            float       rayT = 0, axisT = 0;
                            const float distance = distanceRayToSegment(ray, a, b, rayT, axisT);
                            if (rayT < 0 || distance > threshold || distance >= bestDistance)
                                return;
                            if (gizmo.mode != EngineGizmoMode::Rotate && a == origin && axisT < 0.08f)
                                return;
                            bestAxis     = handleAxes[i];
                            bestDistance = distance;
                        });
        }

        return bestAxis;
    }

    void EngineGizmoSystem::beginDrag(EngineGizmoStateComponent&       gizmo,
                                      EngineToolInputCaptureComponent& capture,
                                      const glm::mat4&                 worldMatrix,
                                      const EngineToolPickRay&         ray,
                                      Entity                           entity)
    {
        const glm::vec3 axis   = axisDirection(gizmo, worldMatrix, gizmo.hoveredAxis);
        const glm::vec3 origin = gts::transform::worldPositionFromMatrix(worldMatrix);

        glm::vec3 side = glm::cross(ray.direction, axis);
        if (glm::length(side) <= 0.0001f)
            side = std::abs(axis.y) > 0.8f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);

        glm::vec3 normal = glm::cross(axis, glm::normalize(side));
        if (glm::length(normal) <= 0.0001f)
            normal = glm::vec3(0.0f, 0.0f, 1.0f);
        normal = gizmo.mode == EngineGizmoMode::Rotate ? axis : glm::normalize(normal);

        const std::optional<glm::vec3> hit = intersectRayPlane(ray, origin, normal);
        if (!hit)
            return;

        gizmo.activeAxis        = gizmo.hoveredAxis;
        gizmo.activeEntity      = entity;
        gizmo.dragAxisWorld     = axis;
        gizmo.dragPlaneNormal   = normal;
        gizmo.dragStartHit      = *hit;
        gizmo.dragStartPosition = origin;
        capture.worldConsumed   = true;
    }

    void EngineGizmoSystem::updateDrag(ECSWorld&                              world,
                                       EngineGizmoStateComponent&             gizmo,
                                       Entity                                 entity,
                                       TransformComponent&                    transform,
                                       const EngineToolPickRay&               ray)
    {
        const std::optional<glm::vec3> hit = intersectRayPlane(ray, gizmo.dragStartPosition, gizmo.dragPlaneNormal);
        if (!hit)
            return;

        const int  axis = static_cast<int>(gizmo.activeAxis) - 1;
        const auto snap = [&](float amount, float step)
        {
            return gizmo.snapEnabled && step > 0 ? std::round(amount / step) * step : amount;
        };
        const float distance = glm::dot(*hit - gizmo.dragStartHit, gizmo.dragAxisWorld);
        switch (gizmo.mode)
        {
        case EngineGizmoMode::Move:
        {
            const glm::vec3 position = gizmo.dragStartPosition + gizmo.dragAxisWorld * snap(distance, gizmo.snapStep);
            const Entity    parent   = world.hasComponent<HierarchyComponent>(entity)
                                           ? world.getComponent<HierarchyComponent>(entity).parent
                                           : INVALID_ENTITY;
            transform.position = parent == INVALID_ENTITY
                                     ? position
                                     : glm::vec3(glm::inverse(gts::transform::resolvedWorldMatrix(world, parent)) *
                                                 glm::vec4(position, 1));
            break;
        }
        case EngineGizmoMode::Scale:
        {
            const float start     = gizmo.dragStart.scale[axis];
            transform.scale[axis] = std::copysign(std::max(0.001f, std::abs(start) + snap(distance, 0.1f)), start);
            break;
        }
        case EngineGizmoMode::Rotate:
        {
            const auto  from  = gizmo.dragStartHit - gizmo.dragStartPosition;
            const auto  to    = *hit - gizmo.dragStartPosition;
            const float angle = std::atan2(glm::dot(gizmo.dragAxisWorld, glm::cross(from, to)), glm::dot(from, to));
            auto        pose  = gizmo.dragStart;
            pose.position     = {};
            pose.scale        = glm::vec3(1);
            const auto rotation =
                glm::rotate(pose.getModelMatrix(), snap(angle, glm::radians(15.0f)), glm::mat3(1.0f)[axis]);
            glm::extractEulerAngleXYZ(rotation, transform.rotation.x, transform.rotation.y, transform.rotation.z);
            break;
        }
        }
        gts::transform::markDirty(world, entity);
    }
} // namespace gts::tools
