#include "SliceRay.h"
#include "EngineGizmoSystem.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <variant>
#include "ActiveCameraViewStateComponent.h"
#include "BoundsComponent.h"
#include "ColliderComponent.h"
#include "ColliderShape.h"
#include "DebugDrawSettingsComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "UiControllerContext.h"
#include "UiNode.h"
#include "UiSystem.h"
#include "UiWidget.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "HiddenVisualComponent.h"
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
            else
            {
                const auto base = tip - axis * (2 * cap);
                visit(tip, base + u * cap);
                visit(tip, base - u * cap);
                visit(tip, base + v * cap);
                visit(tip, base - v * cap);
            }
        }
    } // namespace

    void EngineGizmoSystem::update(const EcsControllerContext& ctx)
    {
        auto& gizmo       = ctx.world.hasAny<EngineGizmoStateComponent>()
                                ? ctx.world.getSingleton<EngineGizmoStateComponent>()
                                : ctx.world.createSingleton<EngineGizmoStateComponent>();
        gizmo.hoveredAxis = EngineGizmoAxis::None;

        auto* ui = gts::ui::controllerContext(ctx).ui;
        if (!ui)
            return;
        if (!ctx.world.hasAny<EngineToolWorkspaceComponent>() || !ctx.world.hasAny<EngineToolStateComponent>() ||
            !ctx.world.hasAny<EngineToolInputCaptureComponent>() || !ctx.world.hasAny<ActiveCameraViewStateComponent>())
        {
            clearDrag(gizmo);
            hideGizmo(*ui);
            return;
        }

        EngineToolStateComponent&             toolState = ctx.world.getSingleton<EngineToolStateComponent>();
        EngineToolInputCaptureComponent&      capture   = ctx.world.getSingleton<EngineToolInputCaptureComponent>();
        const ActiveCameraViewStateComponent& camera    = ctx.world.getSingleton<ActiveCameraViewStateComponent>();

        const auto              selected  = toolState.selection.size() > 1 ? INVALID_ENTITY : toolState.selectedEntity;
        physics::ColliderShape* shape     = nullptr;
        uint32_t                selection = 0;
        if (isValidToolEntity(selected) && ctx.world.hasAny<debugdraw::DebugDrawSettingsComponent>())
        {
            const auto& settings  = ctx.world.getSingleton<debugdraw::DebugDrawSettingsComponent>();
            const auto& highlight = settings.colliderHighlight;
            if (settings.enabled && highlight.entity == selected && highlight.shape &&
                ctx.world.hasComponent<ColliderComponent>(selected))
            {
                auto& shapes = ctx.world.getComponent<ColliderComponent>(selected).shapes;
                if (highlight.shape <= shapes.size() &&
                    settings.colliderFilter(ctx.world, selected).shows(shapes[highlight.shape - 1]))
                {
                    selection = highlight.shape;
                    shape     = &shapes[selection - 1];
                }
            }
        }

        if (isDragging(gizmo) && (!toolState.visible || !capture.primaryDown || capture.primaryReleased ||
                                  gizmo.activeEntity != selected || gizmo.dragShape != selection))
        {
            clearDrag(gizmo);
            capture.worldConsumed = true;
        }

        const auto& workspace = ctx.world.getSingleton<EngineToolWorkspaceComponent>();
        const bool  meshScale = shape && gizmo.mode == EngineGizmoMode::Scale &&
                                std::holds_alternative<physics::TriangleMesh>(shape->geometry);
        if (ctx.world.hasComponent<rendering::HiddenVisualComponent>(selected) || capture.worldConsumed || meshScale ||
            !toolState.visible || !gizmo.enabled || !camera.valid || selected == toolState.gridSelection ||
            (!workspace.isolated && workspace.activeWorkspace != ToolWorkspace::World) ||
            !isValidToolEntity(selected) || isToolInternalEntity(ctx.world, selected) ||
            linkedPrefabParent(ctx.world, selected) != INVALID_ENTITY ||
            !ctx.world.hasComponent<TransformComponent>(selected) ||
            !ctx.world.hasComponent<WorldTransformComponent>(selected))
        {
            clearDrag(gizmo);
            hideGizmo(*ui);
            return;
        }

        if (!insideSlice(ctx.world, ctx.world.getComponent<WorldTransformComponent>(selected).matrix[3].y))
        {
            clearDrag(gizmo);
            hideGizmo(*ui);
            return;
        }
        auto       worldMatrix  = ctx.world.getComponent<WorldTransformComponent>(selected).matrix;
        const auto boundsCenter = [&](Entity entity)
        {
            const auto& bounds = ctx.world.getComponent<BoundsComponent>(entity);
            return (bounds.min + bounds.max) * 0.5f;
        };
        glm::vec3 localPivot{0};
        if (shape)
            worldMatrix *= shape->localBoundsTransform().getModelMatrix();
        else if (ctx.world.hasComponent<BoundsComponent>(selected))
            localPivot = boundsCenter(selected);
        else if (ctx.world.hasComponent<HierarchyComponent>(selected))
        {
            // A prefab root can be far from the parts it owns.
            size_t     count          = 0;
            const auto collectCenters = [&](const auto& self, Entity parent, const glm::mat4& relative) -> void
            {
                for (const Entity child : ctx.world.getComponent<HierarchyComponent>(parent).children)
                {
                    if (ctx.world.getComponent<HierarchyComponent>(child).ownedAttachmentName.empty() ||
                        !ctx.world.hasComponent<TransformComponent>(child))
                        continue;

                    const auto local = relative * ctx.world.getComponent<TransformComponent>(child).getModelMatrix();
                    if (ctx.world.hasComponent<BoundsComponent>(child))
                    {
                        localPivot += glm::vec3(local * glm::vec4(boundsCenter(child), 1));
                        ++count;
                    }
                    else
                        self(self, child, local);
                }
            };
            collectCenters(collectCenters, selected, glm::mat4(1));
            if (count > 0)
                localPivot /= static_cast<float>(count);
        }
        worldMatrix[3]    = worldMatrix * glm::vec4(localPivot, 1);
        const float depth = (camera.viewProjMatrix * worldMatrix[3]).w;
        if (depth <= 0.0f)
        {
            clearDrag(gizmo);
            hideGizmo(*ui);
            return;
        }
        // Keep the handles the same apparent size as the camera moves.
        gizmo.handleLength = 0.32f * depth / std::abs(camera.projMatrix[1][1]);

        const bool overViewport = capture.pointerOverViewport && !capture.pointerOverToolUi && !capture.toolUiPressed;
        const auto ray          = overViewport || isDragging(gizmo)
                                      ? buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY)
                                      : std::nullopt;
        if (ray && isDragging(gizmo))
        {
            capture.worldConsumed = true;
            try
            {
                updateDrag(ctx.world, gizmo, selected, shape, localPivot, *ray);
            }
            catch (const std::invalid_argument& error)
            {
                toolState.status = error.what();
            }
        }
        else if (ray)
        {
            gizmo.hoveredAxis = pickAxis(gizmo, worldMatrix, *ray);
            if (gizmo.hoveredAxis != EngineGizmoAxis::None)
                capture.worldConsumed = true;
            if (capture.primaryPressed && gizmo.hoveredAxis != EngineGizmoAxis::None)
            {
                gizmo.dragShape = selection;
                gizmo.dragStart =
                    shape ? shape->localBoundsTransform() : ctx.world.getComponent<TransformComponent>(selected);
                beginDrag(gizmo, worldMatrix, *ray, selected);
            }
        }

        drawGizmo(*ui, camera, gizmo, worldMatrix);
    }

    bool EngineGizmoSystem::isDragging(const EngineGizmoStateComponent& gizmo)
    {
        return gizmo.activeAxis != EngineGizmoAxis::None && gizmo.activeEntity.id != InvalidEntityId;
    }

    void EngineGizmoSystem::clearDrag(EngineGizmoStateComponent& gizmo)
    {
        if (isDragging(gizmo))
            gizmo.completedEntity = gizmo.activeEntity;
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

    void EngineGizmoSystem::hideGizmo(UiSystem& ui)
    {
        if (overlay == UI_INVALID_MOUNT)
            return;
        ui.destroyMount(overlay);
        overlay = UI_INVALID_MOUNT;
        lines.clear();
    }

    void EngineGizmoSystem::drawGizmo(UiSystem&                             ui,
                                      const ActiveCameraViewStateComponent& camera,
                                      const EngineGizmoStateComponent&      gizmo,
                                      const glm::mat4&                      worldMatrix)
    {
        if (overlay == UI_INVALID_MOUNT)
            overlay = ui.createMount({.name = "Transform handles", .attachment = {}});
        const auto root   = ui.mountRoot(overlay);
        auto       layout = gts::ui::fillLayout();
        layout.clipMode   = UiClipMode::ClipChildren;
        ui.setLayout(root, layout);

        // Project the handles closer along the same sight lines so the selected mesh
        // cannot hide its own pivot. Picking and dragging stay at the real depth.
        // The viewport overlay now does this directly. A camera-relative debug mesh
        // reaches geometry upload one frame after the camera that positioned it.
        constexpr std::array colors{UiColor{1, 0.18f, 0.14f}, UiColor{0.12f, 0.94f, 0.35f}, UiColor{0.18f, 0.52f, 1}};
        const auto           axes   = axisDirections(gizmo, worldMatrix);
        const auto           origin = gts::transform::worldPositionFromMatrix(worldMatrix);
        size_t               used   = 0;
        for (size_t i = 0; i < axes.size(); ++i)
        {
            const auto  axis       = handleAxes[i];
            const bool  emphasized = axis == gizmo.hoveredAxis || axis == gizmo.activeAxis;
            const auto  color      = emphasized ? UiColor{1, 0.83f, 0.16f} : colors[i];
            const float thickness  = emphasized ? 0.006f : 0.004f;
            visitHandle(gizmo,
                        origin,
                        axes[i],
                        [&](const glm::vec3& a, const glm::vec3& b)
                        {
                            // The overlay clips segments crossing the viewport edges.
                            const auto start = camera.projectToViewport(a, ViewportClip::DepthOnly);
                            const auto end   = camera.projectToViewport(b, ViewportClip::DepthOnly);
                            if (!start || !end)
                                return;
                            if (used == lines.size())
                            {
                                const auto line = ui.createNode(UiNodeType::Line, root);
                                ui.setLayout(line, gts::ui::fillLayout());
                                lines.push_back(line);
                            }
                            ui.setPayload(lines[used++],
                                          UiLineData{{start->x, start->y}, {end->x, end->y}, color, thickness});
                        });
        }
        while (lines.size() > used)
        {
            ui.removeNode(lines.back());
            lines.pop_back();
        }
    }

    EngineGizmoAxis EngineGizmoSystem::pickAxis(const EngineGizmoStateComponent& gizmo,
                                                const glm::mat4&                 worldMatrix,
                                                const EngineToolPickRay&         ray)
    {
        const auto      axes      = axisDirections(gizmo, worldMatrix);
        const glm::vec3 origin    = gts::transform::worldPositionFromMatrix(worldMatrix);
        const float     threshold = gizmo.handleLength * 0.085f;

        EngineGizmoAxis bestAxis     = EngineGizmoAxis::None;
        float           bestDistance = std::numeric_limits<float>::max();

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

    void EngineGizmoSystem::beginDrag(EngineGizmoStateComponent& gizmo,
                                      const glm::mat4&           worldMatrix,
                                      const EngineToolPickRay&   ray,
                                      Entity                     entity)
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
    }

    void EngineGizmoSystem::updateDrag(ECSWorld&                  world,
                                       EngineGizmoStateComponent& gizmo,
                                       Entity                     entity,
                                       physics::ColliderShape*    shape,
                                       const glm::vec3&           localPivot,
                                       const EngineToolPickRay&   ray)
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
        // A shape's local space is its owner's frame. A node's is its parent's.
        Entity parent = entity;
        if (!shape)
            parent = world.hasComponent<HierarchyComponent>(entity)
                         ? world.getComponent<HierarchyComponent>(entity).parent
                         : INVALID_ENTITY;
        auto transform = shape ? shape->localBoundsTransform() : world.getComponent<TransformComponent>(entity);
        switch (gizmo.mode)
        {
        case EngineGizmoMode::Move:
        {
            const glm::vec3 delta = gizmo.dragAxisWorld * snap(distance, gizmo.snapStep);
            transform.position =
                gizmo.dragStart.position +
                (parent == INVALID_ENTITY
                     ? delta
                     : glm::inverse(glm::mat3(gts::transform::resolvedWorldMatrix(world, parent))) * delta);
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
        if (gizmo.mode != EngineGizmoMode::Move)
        {
            // Keep the selected centre fixed in parent space as the local basis changes.
            const auto before  = glm::mat3(gizmo.dragStart.getModelMatrix());
            const auto after   = glm::mat3(transform.getModelMatrix());
            transform.position = gizmo.dragStart.position + (before - after) * localPivot;
        }
        if (shape)
        {
            auto proposed     = *shape;
            proposed.position = transform.position;
            proposed.rotation = transform.rotation;
            if (gizmo.mode == EngineGizmoMode::Scale)
                proposed.resizeAxis(axis, transform.scale[axis]);
            proposed.validatePlacement(gts::transform::resolvedWorldMatrix(world, entity));
            *shape = proposed;
            return;
        }
        physics::validateColliderHierarchy(world, entity, parent, transform);
        world.getComponent<TransformComponent>(entity) = transform;
        gts::transform::markDirty(world, entity);
    }
} // namespace gts::tools
