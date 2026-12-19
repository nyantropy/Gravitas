#include "UiSystem.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

UiInteractionResult UiSystem::updateInteraction(const UiInputFrame& input)
{
    return dispatchInput(input).toInteractionResult();
}

UiInteractionResult UiSystem::getLastInteraction() const
{
    return lastDispatchResult.toInteractionResult();
}

const UiDispatchResult& UiSystem::dispatchInput(const UiInputFrame& input, uint64_t frameId)
{
    if (frameId != 0 && lastDispatchResult.dispatched && lastDispatchResult.frameId == frameId)
        return lastDispatchResult;

    lastEvents.clear();
    if (!enabled)
    {
        for (auto& [_, record] : surfaces)
            record.surface.clearInteractionState();

        lastDispatchResult                 = {};
        lastDispatchResult.dispatched      = true;
        lastDispatchResult.frameId         = frameId;
        lastDispatchResult.surface         = defaultSurfaceId;
        lastDispatchResult.pointerX        = input.pointerX;
        lastDispatchResult.pointerY        = input.pointerY;
        lastDispatchResult.scrollX         = input.scrollX;
        lastDispatchResult.scrollY         = input.scrollY;
        lastDispatchResult.primaryDown     = input.primaryDown;
        lastDispatchResult.primaryPressed  = input.primaryPressed;
        lastDispatchResult.primaryReleased = input.primaryReleased;
        lastDispatchResult.cancelPressed   = input.cancelPressed;
        return lastDispatchResult;
    }

    const UiSurfaceId surfaceId = selectInputSurface(input);
    SurfaceRecord*    record    = findSurfaceRecord(surfaceId);
    if (record == nullptr)
    {
        lastDispatchResult            = {};
        lastDispatchResult.dispatched = true;
        lastDispatchResult.frameId    = frameId;
        lastDispatchResult.surface    = UI_INVALID_SURFACE;
        lastDispatchResult.pointerX   = input.pointerX;
        lastDispatchResult.pointerY   = input.pointerY;
        return lastDispatchResult;
    }

    UiSurface&              surface    = record->surface;
    const UiInputFrame      localInput = surface.toLocalInput(input);
    const UiDispatchResult& result     = surface.inputDispatcher().dispatch(surface.document(),
                                                                            surface.focusManager(),
                                                                            surface.modalManager(),
                                                                            surface.navigationGraph(),
                                                                            surface.dragDropManager(),
                                                                            localInput,
                                                                            surface.isEnabled(),
                                                                            surface.id(),
                                                                            frameId);
    lastDispatchResult                 = result;
    propagateDispatchEvents(*record, result.dispatchSequence);
    surface.accessibilityManager().update(surface.document());
    return lastDispatchResult;
}

const UiDispatchResult& UiSystem::dispatchResult() const
{
    return lastDispatchResult;
}

const std::vector<UiEvent>& UiSystem::events() const
{
    return lastEvents;
}

bool UiSystem::propagateEvent(UiEvent event)
{
    if (event.surface == UI_INVALID_SURFACE)
        event.surface = defaultSurfaceId;

    const bool delivered = routeEvent(event);
    lastEvents.push_back(event);
    return delivered;
}

UiModalId UiSystem::pushModal(const UiModalDesc& desc)
{
    return pushModal(defaultSurfaceId, desc);
}

UiModalId UiSystem::pushModal(UiSurfaceId surfaceId, const UiModalDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_MODAL;

    UiDocument&     document   = record->surface.document();
    UiMountManager& mountState = record->surface.mountManager();

    UiModalDesc resolved = desc;
    if (resolved.ownerMount == UI_INVALID_MOUNT && resolved.owner != UI_INVALID_HANDLE)
        resolved.ownerMount = mountState.mountFromNode(document, resolved.owner);
    if (resolved.owner == UI_INVALID_HANDLE && resolved.ownerMount != UI_INVALID_MOUNT)
        resolved.owner = mountState.rootForMount(resolved.ownerMount);
    if (resolved.layer == UI_INVALID_LAYER && resolved.owner != UI_INVALID_HANDLE)
        resolved.layer = document.getNodeLayer(resolved.owner);
    if (resolved.layer == UI_INVALID_LAYER && resolved.ownerMount != UI_INVALID_MOUNT)
        resolved.layer = document.getNodeLayer(mountState.rootForMount(resolved.ownerMount));
    if (resolved.layer == UI_INVALID_LAYER)
        resolved.layer = document.getDefaultLayer();
    const UiModalId modalId =
        record->surface.modalManager().pushModal(document, record->surface.focusManager(), resolved);
    if (modalId != UI_INVALID_MODAL && resolved.openAnimation && resolved.owner != UI_INVALID_HANDLE)
    {
        UiAnimationDesc animation;
        animation.target   = resolved.owner;
        animation.property = UiAnimationProperty::Opacity;
        animation.from     = resolved.openOpacityFrom;
        animation.to       = resolved.openOpacityTo;
        animation.timing   = *resolved.openAnimation;
        record->surface.animationManager().animate(document, std::move(animation));
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return modalId;
}

bool UiSystem::popModal(UiModalId modalId, UiModalDismissReason reason)
{
    return popModal(defaultSurfaceId, modalId, reason);
}

bool UiSystem::popModal(UiSurfaceId surfaceId, UiModalId modalId, UiModalDismissReason reason)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    if (const UiModal* modal = record->surface.modalManager().topModal(); modal != nullptr && modal->id == modalId &&
                                                                          modal->desc.closeAnimation &&
                                                                          modal->desc.owner != UI_INVALID_HANDLE)
    {
        UiAnimationDesc animation;
        animation.target   = modal->desc.owner;
        animation.property = UiAnimationProperty::Opacity;
        animation.to       = modal->desc.closeOpacityTo;
        animation.timing   = *modal->desc.closeAnimation;
        record->surface.animationManager().animate(record->surface.document(), std::move(animation));
        record->commandCacheValid = false;
        commandCache.clear();
    }

    return record->surface.modalManager().popModal(
        record->surface.document(), record->surface.focusManager(), modalId, reason);
}

bool UiSystem::dismissTopModal(UiModalDismissReason reason)
{
    return dismissTopModal(defaultSurfaceId, reason);
}

bool UiSystem::dismissTopModal(UiSurfaceId surfaceId, UiModalDismissReason reason)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    return record->surface.modalManager().dismissTopModal(
        record->surface.document(), record->surface.focusManager(), reason);
}

UiSurfaceId UiSystem::selectInputSurface(const UiInputFrame& input) const
{
    if (input.hasNavigationRequest())
    {
        for (auto it = orderedSurfaces.rbegin(); it != orderedSurfaces.rend(); ++it)
        {
            const SurfaceRecord* record = findSurfaceRecord(*it);
            if (record == nullptr || !record->surface.participatesInInput())
                continue;
            if (record->surface.hasKeyboardOwnership())
                return *it;
        }
    }

    for (auto it = orderedSurfaces.rbegin(); it != orderedSurfaces.rend(); ++it)
    {
        const SurfaceRecord* record = findSurfaceRecord(*it);
        if (record == nullptr || !record->surface.participatesInInput())
            continue;
        if (record->surface.hasPointerOwnership())
            return *it;
    }

    for (auto it = orderedSurfaces.rbegin(); it != orderedSurfaces.rend(); ++it)
    {
        const SurfaceRecord* record = findSurfaceRecord(*it);
        if (record == nullptr || !record->surface.participatesInInput())
            continue;
        if (record->surface.containsScreenPoint(input.pointerX, input.pointerY))
            return *it;
    }

    return surfaces.find(defaultSurfaceId) == surfaces.end() ? UI_INVALID_SURFACE : defaultSurfaceId;
}

void UiSystem::propagateDispatchEvents(SurfaceRecord& record, uint64_t dispatchSequence)
{
    if (dispatchSequence == 0 || record.lastPropagatedDispatchSequence == dispatchSequence)
        return;

    record.lastPropagatedDispatchSequence = dispatchSequence;
    for (UiEvent event : record.surface.inputDispatcher().events())
        propagateEvent(event);
}

bool UiSystem::routeEvent(UiEvent& event)
{
    resolveEventTarget(event);
    if (event.target == UI_INVALID_HANDLE || event.targetPath.empty())
        return false;

    const SurfaceRecord* record = findSurfaceRecord(event.surface);
    if (record == nullptr)
        return false;

    const UiDocument& document  = record->surface.document();
    bool              delivered = false;
    if (event.targetPath.size() > 1)
    {
        event.phase = UiEventPhase::Capture;
        for (size_t i = 0; i + 1 < event.targetPath.size(); ++i)
        {
            assignCurrentEventTarget(event, event.targetPath[i]);
            delivered = deliverEventToCurrentTarget(event) || delivered;
            if (event.consumed || document.findNode(event.target) == nullptr)
                return delivered;
        }
    }

    event.phase = UiEventPhase::Target;
    assignCurrentEventTarget(event, event.target);
    delivered = deliverEventToCurrentTarget(event) || delivered;
    if (event.consumed || document.findNode(event.target) == nullptr)
        return delivered;

    event.phase = UiEventPhase::Bubble;
    for (auto it = event.targetPath.rbegin(); it != event.targetPath.rend(); ++it)
    {
        if (document.findNode(*it) == nullptr)
            return delivered;

        assignCurrentEventTarget(event, *it);
        delivered = deliverEventToCurrentTarget(event) || delivered;
        if (event.consumed || document.findNode(event.target) == nullptr)
            return delivered;
    }

    event.phase              = UiEventPhase::None;
    event.currentTarget      = UI_INVALID_HANDLE;
    event.currentMount       = UI_INVALID_MOUNT;
    event.currentComposition = UI_INVALID_COMPOSITION;
    return delivered;
}

bool UiSystem::deliverEventToCurrentTarget(UiEvent& event)
{
    if (event.currentTarget == UI_INVALID_HANDLE || event.currentComposition == UI_INVALID_COMPOSITION)
    {
        return false;
    }

    auto it = compositions.find(event.currentComposition);
    if (it == compositions.end() || it->second.composition == nullptr || it->second.surface != event.surface)
        return false;

    UiCompositionContext context = makeCompositionContext(event.surface, event.currentMount);
    it->second.composition->onEvent(context, event);
    return true;
}

void UiSystem::resolveEventTarget(UiEvent& event) const
{
    if (event.surface == UI_INVALID_SURFACE)
        event.surface = defaultSurfaceId;

    const SurfaceRecord* record = findSurfaceRecord(event.surface);
    if (record == nullptr)
    {
        event.target = UI_INVALID_HANDLE;
        event.targetPath.clear();
        event.layer             = UI_INVALID_LAYER;
        event.targetMount       = UI_INVALID_MOUNT;
        event.targetComposition = UI_INVALID_COMPOSITION;
        return;
    }

    const UiDocument& document = record->surface.document();
    if (event.target == UI_INVALID_HANDLE || document.findNode(event.target) == nullptr)
    {
        event.target = UI_INVALID_HANDLE;
        event.targetPath.clear();
        event.layer             = UI_INVALID_LAYER;
        event.targetMount       = UI_INVALID_MOUNT;
        event.targetComposition = UI_INVALID_COMPOSITION;
        return;
    }

    event.targetPath        = document.pathFromRoot(event.target);
    event.layer             = document.getNodeLayer(event.target);
    event.targetMount       = record->surface.mountManager().mountFromNode(document, event.target);
    event.targetComposition = compositionFromMount(event.surface, event.targetMount);

    if (const UiNode* node = document.findNode(event.target))
    {
        event.localX = event.pointerX - node->computedLayout.bounds.x;
        event.localY = event.pointerY - node->computedLayout.bounds.y;
    }
}

void UiSystem::assignCurrentEventTarget(UiEvent& event, UiHandle currentTarget) const
{
    const SurfaceRecord* record = findSurfaceRecord(event.surface);
    if (record == nullptr)
    {
        event.currentTarget      = UI_INVALID_HANDLE;
        event.currentMount       = UI_INVALID_MOUNT;
        event.currentComposition = UI_INVALID_COMPOSITION;
        return;
    }

    event.currentTarget      = currentTarget;
    event.currentMount       = record->surface.mountManager().mountFromNode(record->surface.document(), currentTarget);
    event.currentComposition = compositionFromMount(event.surface, event.currentMount);
}
