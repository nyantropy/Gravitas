#include "WorldEditorSession.h"
#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>
#include "ActiveCameraViewStateComponent.h"
#include "BoundsComponent.h"
#include "DebugDrawPrimitives.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolStateComponent.h"
#include "HierarchyComponent.h"
#include "TransformHierarchyHelpers.h"
#include "TransformMatrixHelpers.h"
#include <gtx/quaternion.hpp>

namespace gts::tools
{
    void WorldEditorSession::updatePlacement(const EcsControllerContext& ctx, EngineToolStateComponent& state)
    {
        if (placing == INVALID_ENTITY)
            return;
        auto&       world    = ctx.world;
        const auto  entity   = placing;
        const bool  downward = std::exchange(drop, false);
        Edit        edit;
        const auto* node = findNode(world, entity, &edit.path);
        if (!details || state.selectedEntity != entity || !node)
        {
            placing = INVALID_ENTITY;
            return;
        }
        auto& capture         = world.getSingleton<EngineToolInputCaptureComponent>();
        capture.worldConsumed = true;
        const auto parent =
            transform::resolvedWorldMatrix(world, world.getComponent<HierarchyComponent>(entity).parent);
        auto        pose = parent * node->local.getModelMatrix();
        glm::vec3   foot(0);
        const auto* bounds =
            world.hasComponent<BoundsComponent>(entity) ? &world.getComponent<BoundsComponent>(entity) : nullptr;
        if (bounds)
        {
            foot   = (bounds->min + bounds->max) * 0.5f;
            foot.y = pose[1].y < 0 ? bounds->max.y : bounds->min.y;
        }
        std::optional<EngineToolPickRay> ray;
        if (downward)
        {
            placing = INVALID_ENTITY;
            const glm::vec3 origin(pose * glm::vec4(foot, 1));
            ray = EngineToolPickRay{origin + glm::vec3(0, 0.75f, 0), {0, -1, 0}};
        }
        else if (capture.pointerOverViewport && !capture.pointerOverToolUi && !capture.toolUiPressed &&
                 world.hasAny<ActiveCameraViewStateComponent>())
        {
            const auto& camera = world.getSingleton<ActiveCameraViewStateComponent>();
            if (camera.valid)
                ray = buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY);
        }
        if (!ray)
            return;
        const auto surface = pickToolEntity(world, *ray, root, entity);
        if (!surface)
        {
            if (downward || capture.primaryPressed)
                state.status = "No surface found";
            return;
        }
        const auto point  = ray->origin + ray->direction * surface->distance;
        const auto up     = glm::normalize(glm::vec3(pose[1]));
        const auto normal = alignSlope ? surface->normal : glm::vec3(0, 1, 0);
        pose              = glm::mat4_cast(glm::rotation(up.y < 0 ? -up : up, normal)) * pose;
        pose[3]           = glm::vec4(point - glm::mat3(pose) * foot, 1);
        if (!downward && !capture.primaryPressed)
        {
            if (bounds)
                debugdraw::bounds(world, pose, *bounds, debugdraw::DebugDrawColor::Cyan, 0.007f);
            debugdraw::line(world, point, point + normal * 0.25f, debugdraw::DebugDrawColor::Yellow, 0.012f);
            return;
        }
        try
        {
            TransformComponent local;
            if (!transform::decomposeMatrixToTransform(glm::inverse(parent) * pose, local))
                throw std::runtime_error("Placement would shear the object");
            edit.change = TransformEdit{node->local, local};
            apply(ctx, edit, true, state);
            record(std::move(edit));
            placing      = INVALID_ENTITY;
            state.status = "Placed on surface";
        }
        catch (const std::exception& error)
        {
            state.status = error.what();
        }
    }
} // namespace gts::tools
