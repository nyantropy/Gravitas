#include "UiSystem.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

UiFocusManager& UiSystem::focusManager()
{
    return defaultSurfaceRecord().surface.focusManager();
}

const UiFocusManager& UiSystem::focusManager() const
{
    return defaultSurfaceRecord().surface.focusManager();
}

UiModalManager& UiSystem::modalManager()
{
    return defaultSurfaceRecord().surface.modalManager();
}

const UiModalManager& UiSystem::modalManager() const
{
    return defaultSurfaceRecord().surface.modalManager();
}

UiNavigationGraph& UiSystem::navigationGraph()
{
    return defaultSurfaceRecord().surface.navigationGraph();
}

const UiNavigationGraph& UiSystem::navigationGraph() const
{
    return defaultSurfaceRecord().surface.navigationGraph();
}

UiNavigationGraph* UiSystem::navigationGraph(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.navigationGraph();
}

const UiNavigationGraph* UiSystem::navigationGraph(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.navigationGraph();
}

bool UiSystem::registerNavigationNode(UiHandle handle, const UiNavigationNodeDesc& desc)
{
    return registerNavigationNode(defaultSurfaceId, handle, desc);
}

bool UiSystem::registerNavigationNode(UiSurfaceId surfaceId, UiHandle handle, const UiNavigationNodeDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr || record->surface.document().findNode(handle) == nullptr)
        return false;

    return record->surface.navigationGraph().registerNode(handle, desc);
}

bool UiSystem::unregisterNavigationNode(UiHandle handle)
{
    return unregisterNavigationNode(defaultSurfaceId, handle);
}

bool UiSystem::unregisterNavigationNode(UiSurfaceId surfaceId, UiHandle handle)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.navigationGraph().unregisterNode(handle);
}

UiDragDropManager& UiSystem::dragDropManager()
{
    return defaultSurfaceRecord().surface.dragDropManager();
}

const UiDragDropManager& UiSystem::dragDropManager() const
{
    return defaultSurfaceRecord().surface.dragDropManager();
}

UiDragDropManager* UiSystem::dragDropManager(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.dragDropManager();
}

const UiDragDropManager* UiSystem::dragDropManager(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.dragDropManager();
}

bool UiSystem::registerDragSource(UiHandle handle, const UiDragSourceDesc& desc)
{
    return registerDragSource(defaultSurfaceId, handle, desc);
}

bool UiSystem::registerDragSource(UiSurfaceId surfaceId, UiHandle handle, const UiDragSourceDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr || record->surface.document().findNode(handle) == nullptr)
        return false;

    return record->surface.dragDropManager().registerSource(handle, desc);
}

bool UiSystem::unregisterDragSource(UiHandle handle)
{
    return unregisterDragSource(defaultSurfaceId, handle);
}

bool UiSystem::unregisterDragSource(UiSurfaceId surfaceId, UiHandle handle)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.dragDropManager().unregisterSource(handle);
}

bool UiSystem::registerDropTarget(UiHandle handle, const UiDropTargetDesc& desc)
{
    return registerDropTarget(defaultSurfaceId, handle, desc);
}

bool UiSystem::registerDropTarget(UiSurfaceId surfaceId, UiHandle handle, const UiDropTargetDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr || record->surface.document().findNode(handle) == nullptr)
        return false;

    return record->surface.dragDropManager().registerTarget(handle, desc);
}

bool UiSystem::unregisterDropTarget(UiHandle handle)
{
    return unregisterDropTarget(defaultSurfaceId, handle);
}

bool UiSystem::unregisterDropTarget(UiSurfaceId surfaceId, UiHandle handle)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.dragDropManager().unregisterTarget(handle);
}

UiAnimationId UiSystem::animate(const UiAnimationDesc& desc)
{
    return animate(defaultSurfaceId, desc);
}

UiAnimationId UiSystem::animate(UiSurfaceId surfaceId, const UiAnimationDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_ANIMATION;

    const UiAnimationId id = record->surface.animationManager().animate(record->surface.document(), desc);
    if (id != UI_INVALID_ANIMATION)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return id;
}

UiAnimationId UiSystem::animateOpacity(UiHandle handle, float opacity, const UiAnimationTiming& timing)
{
    return animateOpacity(defaultSurfaceId, handle, opacity, timing);
}

UiAnimationId
UiSystem::animateOpacity(UiSurfaceId surfaceId, UiHandle handle, float opacity, const UiAnimationTiming& timing)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_ANIMATION;

    const UiAnimationId id =
        record->surface.animationManager().animateOpacity(record->surface.document(), handle, opacity, timing);
    if (id != UI_INVALID_ANIMATION)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return id;
}

std::vector<UiAnimationId>
UiSystem::transitionStyleState(UiHandle handle, UiStyleState state, const UiStyleTransitionDesc& desc)
{
    return transitionStyleState(defaultSurfaceId, handle, state, desc);
}

std::vector<UiAnimationId> UiSystem::transitionStyleState(UiSurfaceId                  surfaceId,
                                                          UiHandle                     handle,
                                                          UiStyleState                 state,
                                                          const UiStyleTransitionDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return {};

    std::vector<UiAnimationId> ids = record->surface.animationManager().transitionStyleState(
        record->surface.document(), record->surface.theme(), handle, state, desc);
    if (!ids.empty())
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return ids;
}

bool UiSystem::cancelAnimation(UiAnimationId animationId, bool complete)
{
    return cancelAnimation(defaultSurfaceId, animationId, complete);
}

bool UiSystem::cancelAnimation(UiSurfaceId surfaceId, UiAnimationId animationId, bool complete)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const bool cancelled = record->surface.animationManager().cancel(record->surface.document(), animationId, complete);
    if (cancelled)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return cancelled;
}

uint32_t UiSystem::cancelAnimations(UiHandle handle, bool complete)
{
    return cancelAnimations(defaultSurfaceId, handle, complete);
}

uint32_t UiSystem::cancelAnimations(UiSurfaceId surfaceId, UiHandle handle, bool complete)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return 0;

    const uint32_t cancelled = record->surface.animationManager().cancel(record->surface.document(), handle, complete);
    if (cancelled > 0)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return cancelled;
}

bool UiSystem::isAnimating(UiHandle handle) const
{
    return isAnimating(defaultSurfaceId, handle);
}

bool UiSystem::isAnimating(UiSurfaceId surfaceId, UiHandle handle) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.animationManager().isAnimating(handle);
}

bool UiSystem::isAnimating(UiHandle handle, UiAnimationProperty property) const
{
    return isAnimating(defaultSurfaceId, handle, property);
}

bool UiSystem::isAnimating(UiSurfaceId surfaceId, UiHandle handle, UiAnimationProperty property) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.animationManager().isAnimating(handle, property);
}

UiAnimationFrameResult UiSystem::updateAnimations(float dt)
{
    UiAnimationFrameResult aggregate;
    if (!enabled)
        return aggregate;

    if (tooltipState.owner != UI_INVALID_HANDLE)
        tooltipState.elapsed += std::max(0.0f, dt);

    for (auto& [_, record] : surfaces)
    {
        UiDocument& document = record.surface.document();
        record.surface.animationManager().pruneInvalidNodes(document);
        UiAnimationFrameResult result = record.surface.animationManager().update(document, dt);
        aggregate.active += result.active;
        aggregate.updated += result.updated;
        aggregate.completed += result.completed;
        aggregate.cancelled += result.cancelled;
        if (result.changed())
        {
            record.commandCacheValid = false;
            commandCache.clear();
        }
    }
    return aggregate;
}

UiAccessibilityManager& UiSystem::accessibilityManager()
{
    return defaultSurfaceRecord().surface.accessibilityManager();
}

const UiAccessibilityManager& UiSystem::accessibilityManager() const
{
    return defaultSurfaceRecord().surface.accessibilityManager();
}

UiAccessibilityManager* UiSystem::accessibilityManager(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.accessibilityManager();
}

const UiAccessibilityManager* UiSystem::accessibilityManager(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.accessibilityManager();
}

bool UiSystem::setSemantics(UiHandle handle, const UiSemanticDesc& desc)
{
    return setSemantics(defaultSurfaceId, handle, desc);
}

bool UiSystem::setSemantics(UiSurfaceId surfaceId, UiHandle handle, const UiSemanticDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr || record->surface.document().findNode(handle) == nullptr)
        return false;

    UiSemanticDesc resolved = desc;
    if (resolved.ownerMount == UI_INVALID_MOUNT)
        resolved.ownerMount = record->surface.mountManager().mountFromNode(record->surface.document(), handle);
    return record->surface.accessibilityManager().setSemantic(handle, std::move(resolved));
}

bool UiSystem::clearSemantics(UiHandle handle)
{
    return clearSemantics(defaultSurfaceId, handle);
}

bool UiSystem::clearSemantics(UiSurfaceId surfaceId, UiHandle handle)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.accessibilityManager().clearSemantic(handle);
}

UiSemanticTree UiSystem::accessibilityTree() const
{
    return accessibilityTree(defaultSurfaceId);
}

UiSemanticTree UiSystem::accessibilityTree(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UiSemanticTree{}
                             : record->surface.accessibilityManager().snapshotTree(record->surface.document());
}

UiAccessibilityFrameResult UiSystem::updateAccessibility()
{
    UiAccessibilityFrameResult aggregate;
    for (auto& [_, record] : surfaces)
    {
        UiAccessibilityFrameResult result = record.surface.accessibilityManager().update(record.surface.document());
        aggregate.semanticNodes += result.semanticNodes;
        aggregate.announcements += result.announcements;
        aggregate.pruned += result.pruned;
    }
    return aggregate;
}

void UiSystem::announceAccessibility(UiHandle                        source,
                                     UiAccessibilityAnnouncementKind kind,
                                     const std::string&              text,
                                     UiAccessibilityLiveRegion       liveRegion)
{
    announceAccessibility(defaultSurfaceId, source, kind, text, liveRegion);
}

void UiSystem::announceAccessibility(UiSurfaceId                     surfaceId,
                                     UiHandle                        source,
                                     UiAccessibilityAnnouncementKind kind,
                                     const std::string&              text,
                                     UiAccessibilityLiveRegion       liveRegion)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record != nullptr)
        record->surface.accessibilityManager().announce(source, kind, text, liveRegion);
}

std::vector<UiAccessibilityAnnouncement> UiSystem::drainAccessibilityAnnouncements()
{
    return drainAccessibilityAnnouncements(defaultSurfaceId);
}

std::vector<UiAccessibilityAnnouncement> UiSystem::drainAccessibilityAnnouncements(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? std::vector<UiAccessibilityAnnouncement>{}
                             : record->surface.accessibilityManager().drainAnnouncements();
}

UiBindingManager& UiSystem::bindingManager()
{
    return defaultSurfaceRecord().surface.bindingManager();
}

const UiBindingManager& UiSystem::bindingManager() const
{
    return defaultSurfaceRecord().surface.bindingManager();
}

UiBindingManager* UiSystem::bindingManager(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.bindingManager();
}

const UiBindingManager* UiSystem::bindingManager(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.bindingManager();
}

UiBindingId UiSystem::bind(const UiBindingDesc& desc)
{
    return bind(defaultSurfaceId, desc);
}

UiBindingId UiSystem::bind(UiSurfaceId surfaceId, const UiBindingDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_BINDING;

    UiBindingDesc resolved = desc;
    if (resolved.ownerMount == UI_INVALID_MOUNT && resolved.target != UI_INVALID_HANDLE)
        resolved.ownerMount = record->surface.mountManager().mountFromNode(record->surface.document(), resolved.target);

    const UiBindingId id = record->surface.bindingManager().bind(record->surface.document(),
                                                                 record->surface.animationManager(),
                                                                 std::move(resolved),
                                                                 &record->surface.accessibilityManager());
    if (id != UI_INVALID_BINDING)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return id;
}

bool UiSystem::unbind(UiBindingId bindingId)
{
    return unbind(defaultSurfaceId, bindingId);
}

bool UiSystem::unbind(UiSurfaceId surfaceId, UiBindingId bindingId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record != nullptr && record->surface.bindingManager().unbind(bindingId);
}

uint32_t UiSystem::unbindTarget(UiHandle target)
{
    return unbindTarget(defaultSurfaceId, target);
}

uint32_t UiSystem::unbindTarget(UiSurfaceId surfaceId, UiHandle target)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? 0 : record->surface.bindingManager().unbindTarget(target);
}

UiBindingFrameResult UiSystem::updateBindings()
{
    UiBindingFrameResult aggregate;
    if (!enabled)
        return aggregate;

    for (auto& [_, record] : surfaces)
    {
        UiDocument& document = record.surface.document();
        record.surface.bindingManager().pruneInvalidNodes(document);
        UiBindingFrameResult result = record.surface.bindingManager().update(
            document, record.surface.animationManager(), &record.surface.accessibilityManager());
        aggregate.active += result.active;
        aggregate.evaluated += result.evaluated;
        aggregate.applied += result.applied;
        aggregate.removed += result.removed;
        if (result.changed())
        {
            record.surface.dragDropManager().pruneInvalidNodes(document, record.surface.focusManager());
            record.surface.navigationGraph().pruneInvalidNodes(document);
            record.surface.accessibilityManager().update(document);
            record.surface.modalManager().pruneInvalidModals(document, record.surface.focusManager());
            record.surface.focusManager().pruneInvalidHandles(document);
            record.commandCacheValid = false;
            commandCache.clear();
        }
    }
    return aggregate;
}

UiMountManager& UiSystem::mountManager()
{
    return defaultSurfaceRecord().surface.mountManager();
}

const UiMountManager& UiSystem::mountManager() const
{
    return defaultSurfaceRecord().surface.mountManager();
}
