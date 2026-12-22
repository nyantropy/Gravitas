#include "UiDragDropManager.h"
#include "UiNodeQueries.h"

#include <algorithm>
#include <cmath>

#include "UiNode.h"

void UiDragDropManager::clear()
{
    sources.clear();
    targets.clear();
    context = {};
}

bool UiDragDropManager::registerSource(UiHandle handle, const UiDragSourceDesc& desc)
{
    if (handle == UI_INVALID_HANDLE)
        return false;

    sources[handle] = UiDragSource{handle, desc};
    return true;
}

bool UiDragDropManager::unregisterSource(UiHandle handle)
{
    return sources.erase(handle) > 0;
}

bool UiDragDropManager::registerTarget(UiHandle handle, const UiDropTargetDesc& desc)
{
    if (handle == UI_INVALID_HANDLE)
        return false;

    targets[handle] = UiDropTarget{handle, desc};
    return true;
}

bool UiDragDropManager::unregisterTarget(UiHandle handle)
{
    return targets.erase(handle) > 0;
}

void UiDragDropManager::unregisterSubtree(const UiDocument& document, UiHandle root)
{
    if (root == UI_INVALID_HANDLE)
        return;

    for (auto it = sources.begin(); it != sources.end();)
    {
        if (it->first == root || document.isDescendantOf(it->first, root))
            it = sources.erase(it);
        else
            ++it;
    }

    for (auto it = targets.begin(); it != targets.end();)
    {
        if (it->first == root || document.isDescendantOf(it->first, root))
            it = targets.erase(it);
        else
            ++it;
    }
}

void UiDragDropManager::pruneInvalidNodes(UiDocument& document, UiFocusManager& focusManager)
{
    for (auto it = sources.begin(); it != sources.end();)
    {
        if (document.findNode(it->first) == nullptr)
            it = sources.erase(it);
        else
            ++it;
    }

    for (auto it = targets.begin(); it != targets.end();)
    {
        if (document.findNode(it->first) == nullptr)
            it = targets.erase(it);
        else
            ++it;
    }

    if (context.source != UI_INVALID_HANDLE && document.findNode(context.source) == nullptr)
        cancel(document, focusManager, true, context.pointerId);
    else if (context.target != UI_INVALID_HANDLE && document.findNode(context.target) == nullptr)
        context.target = UI_INVALID_HANDLE;
}

const UiDragSource* UiDragDropManager::findSource(UiHandle handle) const
{
    const auto it = sources.find(handle);
    return it == sources.end() ? nullptr : &it->second;
}

const UiDropTarget* UiDragDropManager::findTarget(UiHandle handle) const
{
    const auto it = targets.find(handle);
    return it == targets.end() ? nullptr : &it->second;
}

UiDragFrameResult UiDragDropManager::update(UiDocument&           document,
                                            UiFocusManager&       focusManager,
                                            const UiModalManager& modalManager,
                                            const UiInputFrame&   input,
                                            UiHandle              hovered,
                                            UiHandle              pointerTarget,
                                            UiPointerId           pointerId)
{
    pruneInvalidNodes(document, focusManager);

    bool startedThisFrame = false;
    if (context.state == UiDragState::Idle)
    {
        if (!input.primaryPressed)
            return {};

        UiHandle source  = UI_INVALID_HANDLE;
        UiHandle current = pointerTarget;
        while (current != UI_INVALID_HANDLE)
        {
            const auto it = sources.find(current);
            if (it != sources.end() && it->second.desc.enabled &&
                gts::ui::detail::isUiNodeVisibleAndEnabled(document, current) &&
                isLayerAvailableForPointer(document, modalManager, current))
            {
                source = current;
                break;
            }
            const UiNode* node = document.findNode(current);
            if (node == nullptr)
                break;
            current = node->parent;
        }
        const UiDragSource* sourceState = findSource(source);
        if (sourceState == nullptr || !sourceState->desc.enabled)
            return {};
        if (input.primaryReleased && sourceState->desc.startThreshold > 0.0f)
            return {};

        context           = {};
        context.state     = UiDragState::Armed;
        context.pointerId = pointerId;
        context.source    = source;
        context.payload   = sourceState->desc.payload;
        context.startX    = input.pointerX;
        context.startY    = input.pointerY;
        context.pointerX  = input.pointerX;
        context.pointerY  = input.pointerY;
        if (sourceState->desc.capturePointer)
            focusManager.capturePointer(document, pointerId, source);

        if (sourceState->desc.startThreshold > 0.0f)
            return snapshotResult();

        context.state    = UiDragState::Dragging;
        startedThisFrame = true;
    }

    if (context.pointerId != pointerId)
        return snapshotResult();

    const float       previousPointerX = context.pointerX;
    const float       previousPointerY = context.pointerY;
    UiDragFrameResult result           = snapshotResult();
    result.pointerX                    = input.pointerX;
    result.pointerY                    = input.pointerY;
    result.deltaX                      = input.pointerX - previousPointerX;
    result.deltaY                      = input.pointerY - previousPointerY;
    context.pointerX                   = input.pointerX;
    context.pointerY                   = input.pointerY;

    if (input.cancelPressed)
        return cancel(document, focusManager, true, pointerId);

    if (context.source == UI_INVALID_HANDLE || !gts::ui::detail::isUiNodeVisibleAndEnabled(document, context.source))
        return cancel(document, focusManager, true, pointerId);

    const UiDragSource* sourceState = findSource(context.source);
    if (sourceState == nullptr || !sourceState->desc.enabled)
        return cancel(document, focusManager, true, pointerId);

    if (!sourceState->desc.allowDrop && (!isLayerAvailableForPointer(document, modalManager, context.source) ||
                                         (!input.primaryDown && !input.primaryPressed && !input.primaryReleased)))
        return cancel(document, focusManager, true, pointerId);

    if (context.state == UiDragState::Armed)
    {
        if (input.primaryReleased || (!input.primaryDown && !input.primaryPressed))
        {
            clearContext(focusManager, pointerId);
            return {};
        }

        const float dx        = input.pointerX - context.startX;
        const float dy        = input.pointerY - context.startY;
        const float threshold = std::max(0.0f, sourceState->desc.startThreshold);
        if (!(dx * dx + dy * dy >= threshold * threshold))
            return result;

        context.state    = UiDragState::Dragging;
        startedThisFrame = true;
    }

    if (context.state != UiDragState::Dragging)
        return result;

    const UiHandle previousTarget = context.target;
    const UiHandle nextTarget     = sourceState->desc.allowDrop
                                        ? resolveTarget(document, modalManager, hovered, context.payload)
                                        : UI_INVALID_HANDLE;
    context.target                = nextTarget;

    result                = snapshotResult();
    result.pointerX       = input.pointerX;
    result.pointerY       = input.pointerY;
    result.deltaX         = input.pointerX - previousPointerX;
    result.deltaY         = input.pointerY - previousPointerY;
    result.started        = startedThisFrame;
    result.moved          = startedThisFrame || std::fabs(result.deltaX) > 0.0f || std::fabs(result.deltaY) > 0.0f;
    result.previousTarget = previousTarget;
    result.targetChanged  = previousTarget != nextTarget;
    result.leftTarget     = previousTarget != UI_INVALID_HANDLE && previousTarget != nextTarget;
    result.enteredTarget  = nextTarget != UI_INVALID_HANDLE && previousTarget != nextTarget;

    if (input.primaryReleased || (!input.primaryDown && !input.primaryPressed))
    {
        result.ended = true;
        const UiNode* target = document.findNode(context.target);
        if (target != nullptr && canDrop(*target))
        {
            result.dropped  = true;
            result.accepted = true;
        }
        else if (sourceState->desc.allowDrop)
        {
            result.rejected = true;
        }
        clearContext(focusManager, pointerId);
    }

    return result;
}

UiHandle UiDragDropManager::resolveTarget(const UiDocument&     document,
                                          const UiModalManager& modalManager,
                                          UiHandle              handle,
                                          const UiDragPayload&  payload) const
{
    UiHandle current = handle;
    while (current != UI_INVALID_HANDLE)
    {
        if (!gts::ui::detail::isSameValidUiHandle(current, context.source))
        {
            const auto it = targets.find(current);
            if (it != targets.end() && it->second.desc.enabled &&
                (it->second.desc.acceptsAnyPayload ||
                 (!payload.type.empty() && std::find(it->second.desc.acceptedPayloadTypes.begin(),
                                                     it->second.desc.acceptedPayloadTypes.end(),
                                                     payload.type) != it->second.desc.acceptedPayloadTypes.end())) &&
                gts::ui::detail::isUiNodeVisibleAndEnabled(document, current) &&
                isLayerAvailableForPointer(document, modalManager, current))
            {
                return current;
            }
        }

        const UiNode* node = document.findNode(current);
        if (node == nullptr)
            return UI_INVALID_HANDLE;
        current = node->parent;
    }
    return UI_INVALID_HANDLE;
}

bool UiDragDropManager::isLayerAvailableForPointer(const UiDocument&     document,
                                                   const UiModalManager& modalManager,
                                                   UiHandle              handle) const
{
    const UiLayerId layer = document.getNodeLayer(handle);
    return !modalManager.isLayerBlockedForPointer(document, layer);
}

UiDragFrameResult UiDragDropManager::snapshotResult() const
{
    UiDragFrameResult result;
    if (context.state == UiDragState::Idle)
        return result;

    result.active    = true;
    result.armed     = context.state == UiDragState::Armed;
    result.dragging  = context.state == UiDragState::Dragging;
    result.pointerId = context.pointerId;
    result.source    = context.source;
    result.target    = context.target;
    result.payload   = context.payload;
    result.startX    = context.startX;
    result.startY    = context.startY;
    result.pointerX  = context.pointerX;
    result.pointerY  = context.pointerY;
    result.deltaX    = context.pointerX - context.startX;
    result.deltaY    = context.pointerY - context.startY;
    return result;
}

UiDragFrameResult UiDragDropManager::cancel(UiDocument& /*document*/,
                                            UiFocusManager& focusManager,
                                            bool            markCancelled,
                                            UiPointerId     pointerId)
{
    UiDragFrameResult result = snapshotResult();
    result.cancelled         = markCancelled && context.state == UiDragState::Dragging;
    result.ended             = context.state == UiDragState::Dragging;
    clearContext(focusManager, pointerId);
    return result;
}

void UiDragDropManager::clearContext(UiFocusManager& focusManager, UiPointerId pointerId)
{
    focusManager.releasePointer(pointerId);
    context = {};
}

bool UiDragDropManager::active() const
{
    return context.state != UiDragState::Idle;
}

bool UiDragDropManager::dragging() const
{
    return context.state == UiDragState::Dragging;
}

const UiDragContext& UiDragDropManager::dragContext() const
{
    return context;
}

bool UiDragDropManager::canDrop(const UiNode& target) const
{
    if (!dragging() || target.handle != context.target)
        return false;

    const UiDropTarget* drop = findTarget(context.target);
    return drop != nullptr && drop->desc.enabled &&
           (!drop->desc.canDrop || drop->desc.canDrop(target, context.payload, context.pointerX, context.pointerY));
}
