#include "UiInputDispatcher.h"
#include <utility>

#include "UiDocument.h"
#include "UiTypes.h"

namespace
{
    void invalidateMissingHandle(const UiDocument& document, UiHandle& handle)
    {
        if (handle != UI_INVALID_HANDLE && document.findNode(handle) == nullptr)
            handle = UI_INVALID_HANDLE;
    }
} // namespace

const UiDispatchResult& UiInputDispatcher::dispatch(UiDocument&         document,
                                                    UiFocusManager&     focusManager,
                                                    UiModalManager&     modalManager,
                                                    UiNavigationGraph&  navigationGraph,
                                                    UiDragDropManager&  dragDropManager,
                                                    const UiInputFrame& input,
                                                    bool                enabled,
                                                    UiSurfaceId         surfaceId,
                                                    uint64_t            frameId)
{
    if (frameId != 0 && lastDispatch.dispatched && lastDispatch.frameId == frameId)
        return lastDispatch;

    if (!enabled)
    {
        dragDropManager.clearContext(focusManager);

        modalManager.clear(document, focusManager);
        focusManager.clear(document);

        UiDispatchResult result;
        result.dispatched              = true;
        result.frameId                 = frameId;
        result.dispatchSequence        = ++dispatchSequence;
        result.surface                 = surfaceId;
        result.pointerX                = input.pointerX;
        result.pointerY                = input.pointerY;
        result.scrollX                 = input.scrollX;
        result.scrollY                 = input.scrollY;
        result.primaryDown             = input.primaryDown;
        result.primaryPressed          = input.primaryPressed;
        result.primaryReleased         = input.primaryReleased;
        result.cancelPressed           = input.cancelPressed;
        result.navigationMoveRequested = input.hasNavigationMove();
        result.navigationSubmitPressed = input.navigationSubmitPressed;
        result.navigationDirection     = input.navigationDirection();
        generatedEvents.clear();
        lastDispatch = result;

        return lastDispatch;
    }

    // Direct dispatcher users may have no font bindings. UiSystem has already
    // measured its surface here. Leave any later focus changes dirty for it.
    document.setViewportSize(1.0f, 1.0f);
    if (hasFlag(document.getDirtyFlags(), UiDirtyFlags::Layout))
        document.updateLayout(1.0f, 1.0f);

    modalManager.pruneInvalidModals(document, focusManager);
    focusManager.pruneInvalidHandles(document);
    navigationGraph.pruneInvalidNodes(document);
    dragDropManager.pruneInvalidNodes(document, focusManager);
    const UiDispatchResult previousDispatch = lastDispatch;

    bool      dismissedByCancel = false;
    UiModalId cancelTarget      = UI_INVALID_MODAL;
    UiHandle  cancelTargetOwner = UI_INVALID_HANDLE;
    const UiHandle textTarget        = focusManager.textInputFocusedNode();
    const bool cancelDrag        = input.cancelPressed && dragDropManager.active();
    if (input.cancelPressed && !cancelDrag)
    {
        if (textTarget != UI_INVALID_HANDLE)
            cancelTargetOwner = textTarget;
        else
        {
            cancelTargetOwner = modalManager.topOwner();
            cancelTarget      = modalManager.routeCancel(document, focusManager, dismissedByCancel);
        }
    }

    modalManager.pruneInvalidModals(document, focusManager);

    UiHandle hovered = UI_INVALID_HANDLE;
    if (input.pointerPresent)
    {
        if (modalManager.restrictsPointerToTopLayer())
            hovered = document.hitTestLayer(modalManager.topLayer(), input.pointerX, input.pointerY);
        else
            hovered = document.hitTest(input.pointerX, input.pointerY);
    }

    const UiLayerId hoveredLayer = document.getNodeLayer(hovered);
    if (modalManager.isLayerBlockedForPointer(document, hoveredLayer))
        hovered = UI_INVALID_HANDLE;
    focusManager.setHovered(document, UI_PRIMARY_POINTER, hovered);

    UiHandle        captured      = focusManager.capturedNode(UI_PRIMARY_POINTER);
    const UiLayerId capturedLayer = document.getNodeLayer(captured);
    if (modalManager.isLayerBlockedForPointer(document, capturedLayer))
    {
        focusManager.releasePointer(UI_PRIMARY_POINTER);
        captured = UI_INVALID_HANDLE;
    }

    const UiHandle  activeBeforeInput = focusManager.activePointerNode(UI_PRIMARY_POINTER);
    const UiLayerId activeLayer       = document.getNodeLayer(activeBeforeInput);
    if (modalManager.isLayerBlockedForPointer(document, activeLayer))
        focusManager.clearActivePointer(document, UI_PRIMARY_POINTER);

    const UiHandle pointerTarget = captured != UI_INVALID_HANDLE ? captured : hovered;

    if (input.primaryPressed)
    {
        if (textTarget != UI_INVALID_HANDLE && pointerTarget == UI_INVALID_HANDLE)
        {
            focusManager.clearFocus(document, UiFocusReason::Pointer);
            focusManager.clearNavigationFocus(UI_PRIMARY_INPUT_DEVICE);
        }
        focusManager.setActivePointer(document, UI_PRIMARY_POINTER, pointerTarget);
        if (pointerTarget != UI_INVALID_HANDLE &&
            focusManager.requestFocus(document, pointerTarget, UiFocusReason::Pointer))
        {
            // Resume navigation from the clicked control instead of the previous keyboard target.
            focusManager.clearNavigationFocus(UI_PRIMARY_INPUT_DEVICE);
        }
    }

    const UiDragFrameResult dragResult =
        dragDropManager.update(document, focusManager, modalManager, input, hovered, pointerTarget, UI_PRIMARY_POINTER);
    const bool suppressClick = dragResult.dragging || dragResult.started || dragResult.dropped || dragResult.rejected ||
                               dragResult.cancelled || dragResult.ended;

    const UiHandle pressed = input.primaryPressed || input.primaryDown
                                 ? focusManager.activePointerNode(UI_PRIMARY_POINTER)
                                 : UI_INVALID_HANDLE;
    UiHandle released = UI_INVALID_HANDLE;
    UiHandle clicked  = UI_INVALID_HANDLE;
    if (cancelDrag)
        focusManager.clearActivePointer(document, UI_PRIMARY_POINTER);
    else if (input.primaryReleased)
    {
        released = focusManager.activePointerNode(UI_PRIMARY_POINTER);
        if (!suppressClick && released != UI_INVALID_HANDLE && released == pointerTarget)
            clicked = released;
        focusManager.clearActivePointer(document, UI_PRIMARY_POINTER);
    }
    else if (!input.primaryDown && !input.primaryPressed)
    {
        focusManager.clearActivePointer(document, UI_PRIMARY_POINTER);
    }

    const bool                  editing = focusManager.textInputFocusedNode() != UI_INVALID_HANDLE;
    const bool                  tabbing = input.navigationNextPressed || input.navigationPreviousPressed;
    const UiNavigationDirection navigationDirection =
        editing && !tabbing ? UiNavigationDirection::None : input.navigationDirection();
    UiNavigationMoveResult      navigationMove;
    const bool                  navigationSuspended = dragDropManager.active() || dragResult.active || dragResult.ended;
    if (!navigationSuspended && navigationDirection != UiNavigationDirection::None)
    {
        navigationMove =
            navigationGraph.move(document, focusManager, modalManager, navigationDirection, UI_PRIMARY_INPUT_DEVICE);
    }

    UiNavigationSubmitResult navigationSubmit;
    if (!navigationSuspended && !editing && input.navigationSubmitPressed)
    {
        navigationSubmit = navigationGraph.submit(document, focusManager, modalManager, UI_PRIMARY_INPUT_DEVICE);
    }

    const UiHandle active  = focusManager.activePointerNode(UI_PRIMARY_POINTER);

    UiDispatchResult result;
    result.dispatched               = true;
    result.frameId                  = frameId;
    result.dispatchSequence         = ++dispatchSequence;
    result.surface                  = surfaceId;
    result.keyboardSurface          = surfaceId;
    result.hovered                  = focusManager.hoveredNode(UI_PRIMARY_POINTER);
    result.focused                  = focusManager.focusedNode();
    result.pressed                  = pressed;
    result.released                 = released;
    result.clicked                  = clicked;
    result.active                   = active;
    result.captured                 = focusManager.capturedNode(UI_PRIMARY_POINTER);
    result.pointerX                 = input.pointerX;
    result.pointerY                 = input.pointerY;
    result.scrollX                  = input.scrollX;
    result.scrollY                  = input.scrollY;
    result.primaryDown              = input.primaryDown;
    result.primaryPressed           = input.primaryPressed;
    result.primaryReleased          = input.primaryReleased;
    result.cancelPressed            = input.cancelPressed;
    result.navigationMoveRequested  = navigationMove.requested;
    result.navigationSubmitPressed  = input.navigationSubmitPressed;
    result.navigationMoved          = navigationMove.moved;
    result.navigationSubmitted      = navigationSubmit.submitted;
    result.navigationRequestBlocked = navigationMove.blocked || navigationSubmit.blocked;
    result.navigationWrapped        = navigationMove.wrapped;
    result.navigationDirection      = navigationDirection;
    result.navigationFrom           = navigationMove.from;
    result.navigationTo             = navigationMove.to;
    result.navigationSubmitTarget   = navigationSubmit.target;
    if (navigationSuspended && (navigationDirection != UiNavigationDirection::None || input.navigationSubmitPressed))
        result.navigationRequestBlocked = true;
    result.dragActive         = dragResult.active || dragDropManager.active();
    result.dragArmed          = dragResult.armed;
    result.dragging           = dragResult.dragging || dragDropManager.dragging();
    result.dragStarted        = dragResult.started;
    result.dragMoved          = dragResult.moved;
    result.dragTargetChanged  = dragResult.targetChanged;
    result.dragEnteredTarget  = dragResult.enteredTarget;
    result.dragLeftTarget     = dragResult.leftTarget;
    result.dragDropped        = dragResult.dropped;
    result.dragAccepted       = dragResult.accepted;
    result.dragRejected       = dragResult.rejected;
    result.dragCancelled      = dragResult.cancelled;
    result.dragEnded          = dragResult.ended;
    result.dragSource         = dragResult.source;
    result.dragTarget         = dragResult.target;
    result.dragPreviousTarget = dragResult.previousTarget;
    result.dragPayload        = dragResult.payload;
    result.dragStartX         = dragResult.startX;
    result.dragStartY         = dragResult.startY;
    result.dragDeltaX         = dragResult.deltaX;
    result.dragDeltaY         = dragResult.deltaY;
    result.cancelTargetModal  = cancelTarget;
    result.cancelTargetOwner  = cancelTargetOwner;
    result.dismissedModal     = dismissedByCancel ? cancelTarget : UI_INVALID_MODAL;
    assignLayers(document, result);

    const UiModalState modalState = modalManager.state();
    result.modalActive            = modalState.active;
    result.modalDepth             = modalState.depth;
    result.modal                  = modalState.modal;
    result.modalOwner             = modalState.owner;
    result.modalMount             = modalState.ownerMount;
    result.modalLayer             = modalState.layer;
    result.pointerBlocked         = modalState.pointerBlocked;
    result.keyboardBlocked        = modalState.keyboardBlocked;
    result.navigationBlocked      = modalState.navigationBlocked;
    result.textBlocked            = modalState.textBlocked;

    result.pointerConsumed = result.hovered != UI_INVALID_HANDLE || result.pressed != UI_INVALID_HANDLE ||
                             result.released != UI_INVALID_HANDLE || result.clicked != UI_INVALID_HANDLE ||
                             result.active != UI_INVALID_HANDLE || result.captured != UI_INVALID_HANDLE ||
                             result.dragActive || result.dragStarted || result.dragMoved || result.dragDropped ||
                             result.dragRejected || result.dragCancelled || result.pointerBlocked;
    if ((result.scrollX != 0.0f || result.scrollY != 0.0f) && result.hovered != UI_INVALID_HANDLE)
        result.pointerConsumed = true;
    result.cancelConsumed = cancelDrag || result.cancelTargetModal != UI_INVALID_MODAL ||
                            (input.cancelPressed && textTarget != UI_INVALID_HANDLE);
    result.keyboardConsumed =
        focusManager.focusedNode() != UI_INVALID_HANDLE || result.keyboardBlocked || result.cancelConsumed;
    result.navigationConsumed = focusManager.navigationFocusedNode(UI_PRIMARY_INPUT_DEVICE) != UI_INVALID_HANDLE ||
                                navigationMove.adjustRequested || result.navigationMoved ||
                                result.navigationSubmitted || result.navigationRequestBlocked ||
                                result.navigationBlocked;
    result.textInputConsumed  = focusManager.textInputFocusedNode() != UI_INVALID_HANDLE || result.textBlocked;

    {

        generatedEvents.clear();

        if (textTarget != UI_INVALID_HANDLE && textTarget == focusManager.textInputFocusedNode())
        {
            for (const auto& key : input.keyboardEvents)
            {
                const auto type     = key.textCodepoint != 0 ? UiEventType::TextInput
                                      : key.pressed          ? UiEventType::KeyDown
                                                             : UiEventType::KeyUp;
                UiEvent    event    = makeEvent(document, type, textTarget, result);
                event.keyCode       = static_cast<int>(key.key);
                event.modifiers     = static_cast<uint32_t>(key.mods);
                event.textCodepoint = key.textCodepoint;
                generatedEvents.push_back(std::move(event));
            }
        }

        if (previousDispatch.hovered != result.hovered)
        {
            if (previousDispatch.hovered != UI_INVALID_HANDLE)
                generatedEvents.push_back(
                    makeEvent(document, UiEventType::PointerLeave, previousDispatch.hovered, result));
            if (result.hovered != UI_INVALID_HANDLE)
                generatedEvents.push_back(makeEvent(document, UiEventType::PointerEnter, result.hovered, result));
        }

        const UiHandle pointerTarget = result.captured != UI_INVALID_HANDLE ? result.captured : result.hovered;
        if (pointerTarget != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::PointerMove, pointerTarget, result));

        if (result.primaryPressed && result.pressed != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::PointerDown, result.pressed, result));

        if (result.primaryReleased && result.released != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::PointerUp, result.released, result));

        if (result.clicked != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::PointerClick, result.clicked, result));

        if ((result.scrollX != 0.0f || result.scrollY != 0.0f) && result.hovered != UI_INVALID_HANDLE)
        {
            const auto* source = dragDropManager.findSource(result.dragSource);
            if (!source || source->desc.allowDrop)
                generatedEvents.push_back(makeEvent(document, UiEventType::PointerWheel, result.hovered, result));
        }

        if (result.dragStarted && result.dragSource != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragStart, result.dragSource, result));

        if (result.dragLeftTarget && result.dragPreviousTarget != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragLeave, result.dragPreviousTarget, result));

        if (result.dragEnteredTarget && result.dragTarget != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragEnter, result.dragTarget, result));

        if (result.dragMoved && result.dragSource != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragMove, result.dragSource, result));

        if (result.dragging && result.dragTarget != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragOver, result.dragTarget, result));

        if (result.dragDropped && result.dragTarget != UI_INVALID_HANDLE)
        {
            generatedEvents.push_back(makeEvent(document, UiEventType::DragDrop, result.dragTarget, result));
            if (result.dragAccepted)
                generatedEvents.push_back(makeEvent(document, UiEventType::DragAccept, result.dragTarget, result));
        }
        else if (result.dragRejected && result.dragSource != UI_INVALID_HANDLE)
        {
            generatedEvents.push_back(makeEvent(document, UiEventType::DragReject, result.dragSource, result));
        }

        if (result.dragCancelled && result.dragSource != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragCancel, result.dragSource, result));

        if (result.dragEnded && result.dragSource != UI_INVALID_HANDLE)
            generatedEvents.push_back(makeEvent(document, UiEventType::DragEnd, result.dragSource, result));

        if (navigationMove.adjustRequested)
            generatedEvents.push_back(makeEvent(document, UiEventType::NavigationAdjust, result.navigationTo, result));

        if (result.navigationMoved && result.navigationTo != UI_INVALID_HANDLE)
        {
            generatedEvents.push_back(makeEvent(document, UiEventType::NavigationMove, result.navigationTo, result));
            if (result.navigationWrapped)
                generatedEvents.push_back(
                    makeEvent(document, UiEventType::NavigationWrap, result.navigationTo, result));
        }

        if (result.navigationRequestBlocked)
        {
            UiHandle target = result.focused;
            if (target == UI_INVALID_HANDLE)
                target = result.navigationFrom;
            if (target != UI_INVALID_HANDLE)
                generatedEvents.push_back(makeEvent(document, UiEventType::NavigationBlocked, target, result));
        }

        if (result.navigationSubmitted && result.navigationSubmitTarget != UI_INVALID_HANDLE)
        {
            generatedEvents.push_back(
                makeEvent(document, UiEventType::NavigationSubmit, result.navigationSubmitTarget, result));
        }

        if (result.cancelPressed && !cancelDrag)
        {
            UiHandle target = cancelTargetOwner;
            if (target == UI_INVALID_HANDLE)
                target = result.focused;
            if (target != UI_INVALID_HANDLE)
            {
                UiEvent event   = makeEvent(document, UiEventType::NavigationCancel, target, result);
                event.pointerId = 0;
                event.deviceId  = UI_PRIMARY_INPUT_DEVICE;
                generatedEvents.push_back(event);
            }
        }

        if (previousDispatch.focused != result.focused)
        {
            if (previousDispatch.focused != UI_INVALID_HANDLE)
                generatedEvents.push_back(
                    makeEvent(document, UiEventType::FocusLost, previousDispatch.focused, result));
            if (result.focused != UI_INVALID_HANDLE)
                generatedEvents.push_back(makeEvent(document, UiEventType::FocusGained, result.focused, result));
        }
    }
    lastDispatch = result;
    return lastDispatch;
}

void UiInputDispatcher::leaveSurface(UiDocument& document, UiFocusManager& focus, UiVec2 pointer, bool clearFocus)
{
    focus.setHovered(document, UI_PRIMARY_POINTER, UI_INVALID_HANDLE);
    if (clearFocus)
    {
        // A click in the scene has no widget target to take focus from the toolbar.
        focus.clearFocus(document, UiFocusReason::Pointer);
        focus.clearNavigationFocus(UI_PRIMARY_INPUT_DEVICE);
    }

    UiDispatchResult result;
    result.dispatchSequence = ++dispatchSequence;
    result.surface          = lastDispatch.surface;
    result.pointerX         = pointer.x;
    result.pointerY         = pointer.y;
    result.focused          = focus.focusedNode();
    result.focusedLayer     = document.getNodeLayer(result.focused);
    generatedEvents.clear();
    if (lastDispatch.hovered != UI_INVALID_HANDLE)
        generatedEvents.push_back(makeEvent(document, UiEventType::PointerLeave, lastDispatch.hovered, result));
    if (clearFocus && lastDispatch.focused != UI_INVALID_HANDLE)
        generatedEvents.push_back(makeEvent(document, UiEventType::FocusLost, lastDispatch.focused, result));
    lastDispatch = result;
}

void UiInputDispatcher::clear()
{
    lastDispatch = {};
    generatedEvents.clear();
    dispatchSequence = 0;
}

void UiInputDispatcher::pruneMissingHandles(const UiDocument& document)
{
    invalidateMissingHandle(document, lastDispatch.hovered);
    invalidateMissingHandle(document, lastDispatch.focused);
    invalidateMissingHandle(document, lastDispatch.pressed);
    invalidateMissingHandle(document, lastDispatch.released);
    invalidateMissingHandle(document, lastDispatch.clicked);
    invalidateMissingHandle(document, lastDispatch.active);
    invalidateMissingHandle(document, lastDispatch.captured);
    invalidateMissingHandle(document, lastDispatch.navigationFrom);
    invalidateMissingHandle(document, lastDispatch.navigationTo);
    invalidateMissingHandle(document, lastDispatch.navigationSubmitTarget);
    invalidateMissingHandle(document, lastDispatch.dragSource);
    invalidateMissingHandle(document, lastDispatch.dragTarget);
    invalidateMissingHandle(document, lastDispatch.dragPreviousTarget);
    assignLayers(document, lastDispatch);
}

void UiInputDispatcher::assignLayers(const UiDocument& document, UiDispatchResult& result) const
{
    result.hoveredLayer  = document.getNodeLayer(result.hovered);
    result.focusedLayer  = document.getNodeLayer(result.focused);
    result.pressedLayer  = document.getNodeLayer(result.pressed);
    result.releasedLayer = document.getNodeLayer(result.released);
    result.clickedLayer  = document.getNodeLayer(result.clicked);
    result.activeLayer   = document.getNodeLayer(result.active);
    result.capturedLayer = document.getNodeLayer(result.captured);
}

const UiDispatchResult& UiInputDispatcher::dispatchResult() const
{
    return lastDispatch;
}

UiInteractionResult UiInputDispatcher::interactionResult() const
{
    return lastDispatch.toInteractionResult();
}

const std::vector<UiEvent>& UiInputDispatcher::events() const
{
    return generatedEvents;
}

UiEvent UiInputDispatcher::makeEvent(const UiDocument&       document,
                                     UiEventType             type,
                                     UiHandle                target,
                                     const UiDispatchResult& result) const
{
    UiEvent event;
    event.type      = type;
    event.surface   = result.surface;
    event.layer     = document.getNodeLayer(target);
    event.target    = target;
    event.timestamp = result.dispatchSequence;
    event.deviceId  = UI_PRIMARY_INPUT_DEVICE;
    event.pointerX  = result.pointerX;
    event.pointerY  = result.pointerY;
    switch (type)
    {
    case UiEventType::FocusLost:
    case UiEventType::FocusGained:
        event.pointerId = 0;
        break;
    case UiEventType::NavigationMove:
    case UiEventType::NavigationAdjust:
    case UiEventType::NavigationWrap:
    case UiEventType::NavigationBlocked:
    case UiEventType::NavigationSubmit:
        event.pointerId           = 0;
        event.navigationDirection = result.navigationDirection;
        break;
    case UiEventType::DragStart:
    case UiEventType::DragLeave:
    case UiEventType::DragEnter:
    case UiEventType::DragMove:
    case UiEventType::DragOver:
    case UiEventType::DragDrop:
    case UiEventType::DragAccept:
    case UiEventType::DragReject:
    case UiEventType::DragCancel:
    case UiEventType::DragEnd:
        event.pointerId    = UI_PRIMARY_POINTER;
        event.dragSource   = result.dragSource;
        event.dragTarget   = result.dragTarget;
        event.dragPayload  = result.dragPayload;
        event.dragAccepted = result.dragAccepted;
        break;
    default:
        event.pointerId = UI_PRIMARY_POINTER;
        event.scrollX   = result.scrollX;
        event.scrollY   = result.scrollY;
        break;
    }
    return event;
}
