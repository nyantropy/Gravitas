#include "EngineToolWorldPickerSystem.h"
#include "ActiveCameraViewStateComponent.h"
#include <optional>
#include "BoundsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    void EngineToolWorldPickerSystem::update(const EcsControllerContext& ctx)
    {
        if (!ctx.world.hasAny<EngineToolStateComponent>())
            return;

        EngineToolStateComponent& state = ctx.world.getSingleton<EngineToolStateComponent>();
        if (!state.visible)
        {
            state.hoveredEntity = invalidToolEntity();
            cacheValid          = false;
            return;
        }

        if (!ctx.world.hasAny<EngineToolInputCaptureComponent>() || !ctx.world.hasAny<ActiveCameraViewStateComponent>())
        {
            state.hoveredEntity = invalidToolEntity();
            cacheValid          = false;
            return;
        }

        const EngineToolInputCaptureComponent& capture = ctx.world.getSingleton<EngineToolInputCaptureComponent>();
        if (capture.pointerOverToolUi || capture.toolUiPressed || capture.worldConsumed || !capture.pointerOverViewport)
        {
            state.hoveredEntity = invalidToolEntity();
            cacheValid          = false;
            return;
        }

        const ActiveCameraViewStateComponent& camera = ctx.world.getSingleton<ActiveCameraViewStateComponent>();
        if (!camera.valid)
        {
            state.hoveredEntity = invalidToolEntity();
            cacheValid          = false;
            return;
        }

        const bool pointerChanged =
            !cacheValid || capture.viewportPointerX != cachedPointerX || capture.viewportPointerY != cachedPointerY;
        const bool cameraChanged = !cacheValid || camera.viewProjMatrix != cachedViewProjMatrix;
        const bool shouldPick    = pointerChanged || cameraChanged || capture.primaryPressed;

        if (!shouldPick)
        {
            if ((!isValidToolEntity(cachedHoveredEntity) ||
                 (ctx.world.hasComponent<WorldTransformComponent>(cachedHoveredEntity) &&
                  ctx.world.hasComponent<BoundsComponent>(cachedHoveredEntity) &&
                  !isToolInternalEntity(ctx.world, cachedHoveredEntity) &&
                  entitySelectable(ctx.world, cachedHoveredEntity))))
            {
                state.hoveredEntity = cachedHoveredEntity;
                return;
            }

            cacheValid = false;
        }

        const std::optional<EngineToolPickRay> ray =
            buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY);
        if (!ray)
        {
            state.hoveredEntity = invalidToolEntity();
            cacheValid          = false;
            return;
        }

        const auto   hit          = pickToolEntity(ctx.world, *ray);
        const Entity pickedEntity = hit ? hit->entity : invalidToolEntity();

        state.hoveredEntity  = pickedEntity;
        cachedHoveredEntity  = pickedEntity;
        cachedPointerX       = capture.viewportPointerX;
        cachedPointerY       = capture.viewportPointerY;
        cachedViewProjMatrix = camera.viewProjMatrix;
        cacheValid           = true;

        if (capture.primaryPressed && isValidToolEntity(pickedEntity))
        {
            state.selectedEntity  = pickedEntity;
            state.selectionSource = EngineToolSelectionSource::WorldPick;

            state.status = "SELECTED " + entityDisplayName(ctx.world, pickedEntity);
        }
    }

} // namespace gts::tools
