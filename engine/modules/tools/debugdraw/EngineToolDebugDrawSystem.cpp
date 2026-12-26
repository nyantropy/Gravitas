#include "EngineToolDebugDrawSystem.h"
#include <array>
#include <optional>
#include <unordered_map>
#include "ActiveCameraViewStateComponent.h"
#include "BoundsComponent.h"
#include "CameraDescriptionComponent.h"
#include "ColliderComponent.h"
#include "DebugDrawPrimitives.h"
#include "DebugDrawBatchPrimitives.h"
#include <span>
#include "DebugDrawSettingsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolCameraStateComponent.h"
#include "EngineGizmoStateComponent.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "EngineToolWorkspaceComponent.h"
#include "ToolWorkspace.h"
#include "GlmConfig.h"
#include "RendererCameraSceneFeature.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    namespace
    {
        constexpr float CameraMarkerHalfSize = 0.34f;
        constexpr float CameraMarkerLength   = CameraMarkerHalfSize * 1.55f;
    } // namespace

    void EngineToolDebugDrawSystem::update(const EcsControllerContext& ctx)
    {
        if (!ctx.world.hasAny<EngineToolStateComponent>())
            return;

        const EngineToolStateComponent& state = ctx.world.getSingleton<EngineToolStateComponent>();
        if (!state.visible)
            return;

        gts::debugdraw::DebugDrawSettingsComponent& settings = gts::debugdraw::ensureSettings(ctx.world);
        if (!settings.enabled)
            return;

        gts::debugdraw::DebugDrawQueueComponent& queue     = gts::debugdraw::ensureQueue(ctx.world);
        const float                              thickness = settings.lineThickness;
        if (settings.showColliders &&
            ctx.world.getSingleton<EngineToolWorkspaceComponent>().activeWorkspace == ToolWorkspace::World)
        {
            const auto& highlight = settings.colliderHighlight;
            ctx.world.forEachNonstructural<const WorldTransformComponent, const ColliderComponent>(
                [&](Entity entity, const WorldTransformComponent& transform, const ColliderComponent& collider)
                {
                    const bool selected = entity == state.selectedEntity;
                    const auto shape    = selected && highlight.entity == entity ? highlight.shape : 0;
                    colliderGuides.draw(
                        queue, collider.shapes, transform.matrix, selected ? thickness : thickness * 0.6f, shape);
                });
        }

        if (settings.allBounds)
            drawAllBounds(ctx.world, queue, state, thickness);

        if (settings.showCameras)
            drawCameras(ctx.world, state, thickness);

        if (settings.selectedBounds)
            drawSelectedBounds(ctx.world, queue, state, thickness * 1.35f);

        if (settings.transformAxes && !gizmoOwnsSelectedAxes(ctx.world, state))
            drawSelectedAxes(ctx.world, state, settings, thickness * 1.45f);

        if (settings.cameraFrustum && ctx.world.hasAny<ActiveCameraViewStateComponent>())
        {
            gts::debugdraw::frustum(ctx.world,
                                    ctx.world.getSingleton<ActiveCameraViewStateComponent>(),
                                    gts::debugdraw::DebugDrawColor::Purple,
                                    thickness);
        }

        if (settings.pickRay)
            drawPickRay(ctx.world, settings);
    }

    void EngineToolDebugDrawSystem::drawAllBounds(ECSWorld&                                world,
                                                  gts::debugdraw::DebugDrawQueueComponent& queue,
                                                  const EngineToolStateComponent&          state,
                                                  float                                    thickness)
    {
        ++boundsCacheFrame;
        world.forEach<WorldTransformComponent, BoundsComponent>(
            [&](Entity entity, WorldTransformComponent& worldTransform, BoundsComponent& bounds)
            {
                if (isToolInternalEntity(world, entity))
                    return;

                const bool selected = isValidToolEntity(state.selectedEntity) && entity.id == state.selectedEntity.id;
                const gts::debugdraw::DebugDrawColor color =
                    selected ? gts::debugdraw::DebugDrawColor::Yellow : gts::debugdraw::DebugDrawColor::Grey;
                const float effectiveThickness = selected ? thickness * 1.35f : thickness;
                appendCachedBounds(queue, entity, worldTransform.matrix, bounds, color, effectiveThickness);
            });

        pruneBoundsCache();
    }

    void EngineToolDebugDrawSystem::drawSelectedBounds(ECSWorld&                                world,
                                                       gts::debugdraw::DebugDrawQueueComponent& queue,
                                                       const EngineToolStateComponent&          state,
                                                       float                                    thickness)
    {
        if (!showSelectionBounds(world, state.selectedEntity))
            return;

        gts::debugdraw::bounds(queue,
                               world.getComponent<WorldTransformComponent>(state.selectedEntity).matrix,
                               world.getComponent<BoundsComponent>(state.selectedEntity),
                               gts::debugdraw::DebugDrawColor::Yellow,
                               thickness);
    }

    void EngineToolDebugDrawSystem::drawCameras(ECSWorld& world, const EngineToolStateComponent& state, float thickness)
    {
        if (!world.hasAny<ActiveCameraViewStateComponent>())
            return;
        const auto& activeView = world.getSingleton<ActiveCameraViewStateComponent>();
        if (!activeView.valid)
            return;

        world.forEach<WorldTransformComponent, CameraDescriptionComponent>(
            [&](Entity entity, WorldTransformComponent& worldTransform, CameraDescriptionComponent& camera)
            {
                if (activeView.activeCamera.id == entity.id)
                    return;

                // The tool camera starts inside the game camera's marker.
                const glm::vec3 position = gts::transform::worldPositionFromMatrix(worldTransform.matrix);
                const glm::vec3 viewPosition(activeView.viewMatrix * glm::vec4(position, 1.0f));
                if (glm::length(viewPosition) <= CameraMarkerLength)
                    return;

                const auto color = cameraDebugColor(world, state, entity, camera);
                if (const auto viewProjection = gts::rendering::cameraViewProjection(world, entity))
                    gts::debugdraw::frustumFromViewProj(world, *viewProjection, color, thickness);
                drawCameraMarker(world, position, camera, color, thickness * 1.45f);
            });
    }

    gts::debugdraw::DebugDrawColor EngineToolDebugDrawSystem::cameraDebugColor(ECSWorld&                         world,
                                                                               const EngineToolStateComponent&   state,
                                                                               Entity                            entity,
                                                                               const CameraDescriptionComponent& camera)
    {
        if (isValidToolEntity(state.selectedEntity) && state.selectedEntity.id == entity.id)
        {
            return gts::debugdraw::DebugDrawColor::Yellow;
        }

        if (world.hasAny<EngineToolCameraStateComponent>() &&
            world.getSingleton<EngineToolCameraStateComponent>().toolCameraEntity.id == entity.id)
        {
            return gts::debugdraw::DebugDrawColor::Cyan;
        }

        return camera.active ? gts::debugdraw::DebugDrawColor::Green : gts::debugdraw::DebugDrawColor::Blue;
    }

    void EngineToolDebugDrawSystem::drawCameraMarker(ECSWorld&                         world,
                                                     const glm::vec3&                  position,
                                                     const CameraDescriptionComponent& camera,
                                                     gts::debugdraw::DebugDrawColor    color,
                                                     float                             thickness)
    {
        const glm::vec3 forward = safeNormalized(camera.target - position, {0.0f, 0.0f, -1.0f});
        glm::vec3       right   = glm::cross(forward, camera.up);
        if (glm::dot(right, right) <= 0.000001f)
            right = {1.0f, 0.0f, 0.0f};
        right              = glm::normalize(right);
        const glm::vec3 up = glm::normalize(glm::cross(right, forward));

        const glm::vec3 horizontal = right * CameraMarkerHalfSize;
        const glm::vec3 vertical   = up * CameraMarkerHalfSize;
        const glm::vec3 a          = position - horizontal - vertical;
        const glm::vec3 b          = position + horizontal - vertical;
        const glm::vec3 c          = position + horizontal + vertical;
        const glm::vec3 d          = position - horizontal + vertical;
        const glm::vec3 nose       = position + forward * CameraMarkerLength;

        gts::debugdraw::line(world, a, b, color, thickness);
        gts::debugdraw::line(world, b, c, color, thickness);
        gts::debugdraw::line(world, c, d, color, thickness);
        gts::debugdraw::line(world, d, a, color, thickness);
        gts::debugdraw::line(world, position, nose, color, thickness);
    }

    void EngineToolDebugDrawSystem::drawSelectedAxes(ECSWorld&                                         world,
                                                     const EngineToolStateComponent&                   state,
                                                     const gts::debugdraw::DebugDrawSettingsComponent& settings,
                                                     float                                             thickness)
    {
        if (!isValidToolEntity(state.selectedEntity) || isToolInternalEntity(world, state.selectedEntity) ||
            !world.hasComponent<WorldTransformComponent>(state.selectedEntity))
        {
            return;
        }

        bool  localSpace = false;
        float length     = settings.axisLength;
        if (world.hasAny<EngineGizmoStateComponent>())
        {
            const EngineGizmoStateComponent& gizmo = world.getSingleton<EngineGizmoStateComponent>();
            localSpace                             = gizmo.space == EngineGizmoSpace::Local;
            length                                 = gizmo.handleLength;
        }

        gts::debugdraw::basis(world,
                              world.getComponent<WorldTransformComponent>(state.selectedEntity).matrix,
                              length,
                              thickness,
                              localSpace);
    }

    bool EngineToolDebugDrawSystem::gizmoOwnsSelectedAxes(ECSWorld& world, const EngineToolStateComponent& state)
    {
        return world.hasAny<EngineGizmoStateComponent>() && world.getSingleton<EngineGizmoStateComponent>().enabled &&
               isValidToolEntity(state.selectedEntity) && !isToolInternalEntity(world, state.selectedEntity) &&
               world.hasComponent<WorldTransformComponent>(state.selectedEntity);
    }

    glm::vec3 EngineToolDebugDrawSystem::safeNormalized(const glm::vec3& value, const glm::vec3& fallback)
    {
        if (glm::dot(value, value) <= 0.000001f)
            return fallback;
        return glm::normalize(value);
    }

    void EngineToolDebugDrawSystem::drawPickRay(ECSWorld&                                         world,
                                                const gts::debugdraw::DebugDrawSettingsComponent& settings)
    {
        if (!world.hasAny<EngineToolInputCaptureComponent>() || !world.hasAny<ActiveCameraViewStateComponent>())
        {
            return;
        }

        const EngineToolInputCaptureComponent& capture = world.getSingleton<EngineToolInputCaptureComponent>();
        if (capture.pointerOverToolUi || !capture.pointerOverViewport)
            return;

        const ActiveCameraViewStateComponent& camera = world.getSingleton<ActiveCameraViewStateComponent>();
        if (!camera.valid)
            return;

        const std::optional<EngineToolPickRay> pickRay =
            buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY);
        if (!pickRay)
            return;

        gts::debugdraw::ray(world,
                            pickRay->origin,
                            pickRay->direction,
                            settings.pickRayLength,
                            gts::debugdraw::DebugDrawColor::Cyan,
                            settings.lineThickness);
    }

    void EngineToolDebugDrawSystem::appendCachedBounds(gts::debugdraw::DebugDrawQueueComponent& queue,
                                                       Entity                                   entity,
                                                       const glm::mat4&                         worldMatrix,
                                                       const BoundsComponent&                   bounds,
                                                       gts::debugdraw::DebugDrawColor           color,
                                                       float                                    thickness)
    {
        CachedBoundsLines& cached = boundsLineCache[entity.id];
        if (!cached.valid || cached.worldMatrix != worldMatrix ||
            (cached.bounds.min != bounds.min || cached.bounds.max != bounds.max) || cached.color != color ||
            cached.thickness != thickness)
        {
            cached.worldMatrix = worldMatrix;
            cached.bounds      = bounds;
            cached.color       = color;
            cached.thickness   = thickness;
            cached.lineCount   = gts::debugdraw::buildBoundsLines(worldMatrix, bounds, color, thickness, cached.lines);
            cached.signature   = gts::debugdraw::debugDrawHashLines(
                std::span<const gts::debugdraw::DebugDrawLine>(cached.lines.data(), cached.lineCount));
            cached.valid = true;
        }

        cached.lastSeenFrame = boundsCacheFrame;
        queue.appendLines(color,
                          std::span<const gts::debugdraw::DebugDrawLine>(cached.lines.data(), cached.lineCount),
                          cached.signature);
    }

    void EngineToolDebugDrawSystem::pruneBoundsCache()
    {
        for (auto it = boundsLineCache.begin(); it != boundsLineCache.end();)
        {
            if (it->second.lastSeenFrame == boundsCacheFrame)
            {
                ++it;
                continue;
            }

            it = boundsLineCache.erase(it);
        }
    }

} // namespace gts::tools
