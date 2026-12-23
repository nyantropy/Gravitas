#include "UiSystem.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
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

const UiDispatchResult&
UiSystem::dispatchInput(const UiInputFrame& input, uint64_t frameId, int viewportWidth, int viewportHeight)
{
    if (frameId != 0 && lastDispatchResult.dispatched && lastDispatchResult.frameId == frameId)
        return lastDispatchResult;

    setOutputSize(viewportWidth, viewportHeight);
    lastEvents.clear();
    if (!enabled)
    {
        for (auto& [_, record] : surfaces)
            record.surface.clearInteractionState();
    }

    const UiSurfaceId surfaceId = enabled && input.pointerPresent ? selectPointerSurface(input) : UI_INVALID_SURFACE;
    const auto        keyboardSurface = enabled ? selectKeyboardSurface(surfaceId) : UI_INVALID_SURFACE;
    UiInputFrame      pointerInput    = input;
    std::optional<UiDispatchResult> keyboard;
    if (keyboardSurface != surfaceId && (input.hasNavigationRequest() || !input.keyboardEvents.empty()))
    {
        // Deliver keys to the current owner before a simultaneous press transfers focus.
        UiInputFrame keys   = input;
        keys.pointerPresent = false;
        keys.primaryDown = keys.primaryPressed = keys.primaryReleased = false;
        keys.scrollX = keys.scrollY = 0.0f;
        keyboard                    = dispatchSurfaceInput(*findSurfaceRecord(keyboardSurface), keys, frameId);
        pointerInput                = {.pointerX        = input.pointerX,
                                       .pointerY        = input.pointerY,
                                       .primaryDown     = input.primaryDown,
                                       .primaryPressed  = input.primaryPressed,
                                       .primaryReleased = input.primaryReleased,
                                       .scrollX         = input.scrollX,
                                       .scrollY         = input.scrollY};
    }

    if (enabled && (lastDispatchResult.surface != surfaceId || input.primaryPressed))
    {
        for (auto& [id, other] : surfaces)
        {
            if (id == surfaceId || (id != lastDispatchResult.surface && !input.primaryPressed))
                continue;
            auto&      surface    = other.surface;
            const auto pointer    = surface.document().surfaceMetrics().toLocal({input.pointerX, input.pointerY});
            auto&      dispatcher = surface.inputDispatcher();
            dispatcher.leaveSurface(surface.document(), surface.focusManager(), pointer, input.primaryPressed);
            propagateDispatchEvents(other, dispatcher.dispatchResult().dispatchSequence);
        }
    }

    UiDispatchResult result;
    if (auto* pointerRecord = findSurfaceRecord(surfaceId))
        result = dispatchSurfaceInput(*pointerRecord, pointerInput, frameId);
    else
    {
        tooltipState           = {};
        result.dispatched      = true;
        result.frameId         = frameId;
        result.surface         = enabled ? UI_INVALID_SURFACE : defaultSurfaceId;
        result.pointerX        = input.pointerX;
        result.pointerY        = input.pointerY;
        result.scrollX         = input.scrollX;
        result.scrollY         = input.scrollY;
        result.primaryDown     = input.primaryDown;
        result.primaryPressed  = input.primaryPressed;
        result.primaryReleased = input.primaryReleased;
        result.cancelPressed   = input.cancelPressed;
    }

    result.keyboardSurface = keyboardSurface;
    if (keyboard)
    {
        result.cancelPressed      = keyboard->cancelPressed;
        result.cancelConsumed     = keyboard->cancelConsumed;
        result.keyboardConsumed   = keyboard->keyboardConsumed;
        result.navigationConsumed = keyboard->navigationConsumed;
        result.textInputConsumed  = keyboard->textInputConsumed;
    }
    const bool              surfaceChanged = lastDispatchResult.surface != surfaceId;
    if (surfaceChanged || result.pointerX != lastDispatchResult.pointerX ||
        result.pointerY != lastDispatchResult.pointerY || result.primaryPressed)
        tooltipState.fromNavigation = false;
    if (result.navigationMoved)
        tooltipState.fromNavigation = true;

    const bool     blocked = result.dragActive || result.primaryDown || result.primaryPressed || result.cancelPressed ||
                             result.navigationSubmitted;
    const UiHandle owner =
        blocked ? UI_INVALID_HANDLE : (tooltipState.fromNavigation ? result.focused : result.hovered);
    if (surfaceChanged || owner != tooltipState.owner)
    {
        tooltipState.owner   = owner;
        tooltipState.elapsed = 0.0f;
    }

    lastDispatchResult = std::move(result);
    return lastDispatchResult;
}

const UiDispatchResult&
UiSystem::dispatchSurfaceInput(SurfaceRecord& record, const UiInputFrame& input, uint64_t frameId)
{
    updateSurfaceLayout(record);
    UiSurface&              surface    = record.surface;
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
    propagateDispatchEvents(record, result.dispatchSequence);
    surface.accessibilityManager().update(surface.document());
    return result;
}

UiHandle UiSystem::syncTooltip(UiSurfaceId surfaceId, UiHandle tooltip, UiVec2 size, float delaySeconds)
{
    auto* record = findSurfaceRecord(surfaceId);
    if (!record)
        return UI_INVALID_HANDLE;

    auto&       document = record->surface.document();
    const auto* panel    = document.findNode(tooltip);
    if (!panel)
        return UI_INVALID_HANDLE;

    const auto* owner    = document.findNode(tooltipState.owner);
    const auto* semantic = record->surface.accessibilityManager().semanticDesc(tooltipState.owner);
    bool        show     = enabled && surfaceId == lastDispatchResult.surface && owner && semantic &&
                           semantic->relationships.tooltip == tooltip && tooltipState.elapsed >= delaySeconds;
    for (const auto* node = owner; show && node; node = document.findNode(node->parent))
        show = node->state.visible && node->state.enabled && !node->state.suppressVisuals;

    auto state         = panel->state;
    state.visible      = show;
    state.enabled      = false;
    state.interactable = false;
    if (panel->state != state)
        setState(surfaceId, tooltip, state);
    if (!show)
        return UI_INVALID_HANDLE;

    const UiRect anchor   = tooltipState.fromNavigation
                                ? owner->computedLayout.bounds
                                : UiRect{lastDispatchResult.pointerX, lastDispatchResult.pointerY, 0.0f, 0.0f};
    const auto   position = [](float start, float extent, float length)
    {
        constexpr float gap    = 0.016f;
        const float     after  = start + extent + gap;
        const float     before = start - length - gap;
        return std::clamp(after + length <= 1.0f ? after : before, 0.0f, 1.0f - length);
    };
    UiLayoutSpec layout;
    layout.fixedWidth  = std::clamp(size.x, 0.0f, 1.0f);
    layout.fixedHeight = std::clamp(size.y, 0.0f, 1.0f);
    layout.offsetMin   = {position(anchor.x, anchor.width, layout.fixedWidth),
                          position(anchor.y, anchor.height, layout.fixedHeight)};
    if (panel->layout != layout)
        setLayout(surfaceId, tooltip, layout);
    return tooltipState.owner;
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

bool UiSystem::hasTextInputFocus() const
{
    if (!enabled)
        return false;
    for (const auto& [_, record] : surfaces)
    {
        if (record.surface.participatesInInput() &&
            record.surface.focusManager().textInputFocusedNode() != UI_INVALID_HANDLE)
            return true;
    }
    return false;
}

UiSurfaceId UiSystem::selectKeyboardSurface(UiSurfaceId pointerSurface) const
{
    for (auto it = orderedSurfaces.rbegin(); it != orderedSurfaces.rend(); ++it)
    {
        const auto& surface = surfaces.at(*it).surface;
        if (surface.participatesInInput() && surface.hasKeyboardOwnership())
            return *it;
    }
    return pointerSurface;
}

UiSurfaceId UiSystem::selectPointerSurface(const UiInputFrame& input)
{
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
        auto* record = findSurfaceRecord(*it);
        if (!record || !record->surface.participatesInInput())
            continue;
        auto& surface = record->surface;
        if (!surface.containsScreenPoint(input.pointerX, input.pointerY))
            continue;
        if (surface.desc().passThroughEmpty && !surface.modalManager().hasModal())
        {
            updateSurfaceLayout(*record);
            const auto local = surface.document().surfaceMetrics().toLocal({input.pointerX, input.pointerY});
            if (surface.document().hitTest(local.x, local.y) == UI_INVALID_HANDLE)
                continue;
        }
        return *it;
    }

    return UI_INVALID_SURFACE;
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
