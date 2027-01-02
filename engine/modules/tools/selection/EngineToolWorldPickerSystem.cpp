#include "clipping/HeightClip.h"
#include "EngineToolWorldPickerSystem.h"
#include "ActiveCameraViewStateComponent.h"
#include "../input/ToolDefaultBindings.h"
#include <optional>
#include "BoundsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolInputCaptureComponent.h"
#include "EngineToolRaycast.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolStateComponent.h"
#include "HiddenVisualComponent.h"
#include "ToolPrefabAnchorComponent.h"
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
        const auto limits = rendering::activeHeightClip(ctx.world);
        const bool cameraChanged =
            !cacheValid || limits != cachedLimits || camera.viewProjMatrix != cachedViewProjMatrix;
        const bool shouldPick =
            pointerChanged || cameraChanged || capture.primaryPressed || capture.marker != INVALID_ENTITY;

        if (!shouldPick)
        {
            if ((!isValidToolEntity(cachedHoveredEntity) ||
                 (ctx.world.hasComponent<WorldTransformComponent>(cachedHoveredEntity) &&
                  ctx.world.hasComponent<BoundsComponent>(cachedHoveredEntity) &&
                  !ctx.world.hasComponent<rendering::HiddenVisualComponent>(cachedHoveredEntity) &&
                  !isToolInternalEntity(ctx.world, cachedHoveredEntity) &&
                  entitySelectable(ctx.world, cachedHoveredEntity))))
            {
                state.hoveredEntity = cachedHoveredEntity;
                return;
            }

            cacheValid = false;
        }

        // UI and gizmos have already had the opportunity to consume this press.
        std::optional<EngineToolHit> hit;
        if (capture.marker != INVALID_ENTITY)
        {
            if (const auto target = resolveToolPick(ctx.world, capture.marker, state.editingRoot))
                hit = EngineToolHit{capture.marker, target->selection, 0.f};
        }
        else if (const auto ray = buildToolPickRay(camera, capture.viewportPointerX, capture.viewportPointerY))
            hit = pickToolEntity(ctx.world, *ray, state.editingRoot);

        const Entity pickedEntity = hit ? hit->entity : invalidToolEntity();
        state.hoveredEntity       = pickedEntity;
        cachedHoveredEntity       = pickedEntity;
        cachedPointerX            = capture.viewportPointerX;
        cachedPointerY            = capture.viewportPointerY;
        cachedLimits              = limits;
        cachedViewProjMatrix      = camera.viewProjMatrix;
        cacheValid                = capture.marker == INVALID_ENTITY;

        if (capture.primaryPressed && !hit)
        {
            state.selection.clear();
            state.selectedEntity  = INVALID_ENTITY;
            state.selectionSource = EngineToolSelectionSource::None;
        }
        if (capture.primaryPressed && hit)
        {
            using namespace gts::input::defaults::tools;
            if (ctx.input && (ctx.input->isHeld(ExtendSelectionAction) || ctx.input->isHeld(RangeSelectionAction)))
            {
                state.extendPick = hit->selection;
                return;
            }
            state.selection.clear();
            // Let the document owner resolve this pick against the replacement hierarchy.
            const auto placement = parentOf(ctx.world, hit->selection);
            if (placement != state.editingRoot &&
                ctx.world.hasComponent<ToolPrefabAnchorComponent>(parentOf(ctx.world, placement)))
            {
                state.pickedPlacementChild = hit->selection;
                return;
            }
            state.selectedEntity  = hit->selection;
            state.selectionSource = EngineToolSelectionSource::WorldPick;

            state.status = "SELECTED " + entityDisplayName(ctx.world, hit->selection);
        }
    }

} // namespace gts::tools
