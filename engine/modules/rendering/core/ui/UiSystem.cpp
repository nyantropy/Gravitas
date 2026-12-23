#include "UiSystem.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <variant>

UiSystem::UiSystem(IUiResourceProvider* inResources, ITextClipboard* inClipboard)
    : resources(inResources), clipboard(inClipboard)
{
    recreateDefaultSurface();
}

ITextClipboard* UiSystem::textClipboard() const
{
    return clipboard;
}

void UiSystem::clear()
{
    destroyAllCompositionRecords();
    surfaces.clear();
    orderedSurfaces.clear();
    commandCache.clear();
    emptyCommandBuffer.clear();
    uiAssetRuntime.clearConsumers();
    lastEvents.clear();
    lastDispatchResult = {};
    tooltipState       = {};
    lastMetrics        = {};
    nextCompositionId  = UI_INVALID_COMPOSITION + 1;
    nextSurfaceId      = UI_DEFAULT_SURFACE + 1;
    recreateDefaultSurface();
}

void UiSystem::setEnabled(bool inEnabled)
{
    enabled = inEnabled;
    if (!enabled)
    {
        for (auto& [_, record] : surfaces)
        {
            record.surface.clearInteractionState();
            record.surface.animationManager().clear();
        }
        lastEvents.clear();
        lastDispatchResult = {};
        tooltipState       = {};
    }
}

bool UiSystem::isEnabled() const
{
    return enabled;
}

void UiSystem::setOutputSize(int width, int height)
{
    if (width <= 0 || height <= 0 || (width == output.width && height == output.height))
        return;

    output = RenderViewportRect::full(width, height);
    for (auto& [_, record] : surfaces)
    {
        auto& surface = record.surface;
        surface.document().setSurfaceMetrics(UiSurfaceMetrics(width, height, surface.rect()));
    }
}

UiSurfaceId UiSystem::createSurface(const UiSurfaceDesc& desc)
{
    UiSurfaceDesc     resolved  = desc;
    const UiSurfaceId surfaceId = nextSurfaceId++;
    if (resolved.name.empty())
        resolved.name = "surface-" + std::to_string(surfaceId);

    SurfaceRecord record;
    record.surface.reset(surfaceId, resolved);
    record.surface.document().setSurfaceMetrics(UiSurfaceMetrics(output.width, output.height, record.surface.rect()));
    surfaces.emplace(surfaceId, std::move(record));
    orderedSurfaces.push_back(surfaceId);
    sortSurfaces();
    commandCache.clear();
    return surfaceId;
}

bool UiSystem::destroySurface(UiSurfaceId surfaceId)
{
    if (surfaceId == UI_INVALID_SURFACE || surfaceId == defaultSurfaceId)
        return false;

    auto it = surfaces.find(surfaceId);
    if (it == surfaces.end())
        return false;

    uiAssetRuntime.unregisterConsumersForSurface(surfaceId);
    destroyCompositionRecordsForSurface(surfaceId);
    it->second.surface.clear();
    surfaces.erase(it);
    orderedSurfaces.erase(std::remove(orderedSurfaces.begin(), orderedSurfaces.end(), surfaceId),
                          orderedSurfaces.end());
    if (lastDispatchResult.surface == surfaceId)
    {
        lastDispatchResult = {};
        tooltipState       = {};
    }
    lastEvents.clear();
    commandCache.clear();
    return true;
}

bool UiSystem::setSurfaceDesc(UiSurfaceId surfaceId, const UiSurfaceDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const int  oldOrder = record->surface.order();
    const bool changed  = record->surface.setDesc(desc);
    if (!changed)
        return true;

    if (!record->surface.participatesInInput())
        record->lastPropagatedDispatchSequence = 0;
    record->commandCacheValid = false;
    commandCache.clear();
    if (oldOrder != record->surface.order())
        sortSurfaces();
    return true;
}

UiSurfaceId UiSystem::getDefaultSurface() const
{
    return defaultSurfaceId;
}

UiSurface* UiSystem::findSurface(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface;
}

const UiSurface* UiSystem::findSurface(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface;
}

std::vector<UiSurfaceId> UiSystem::surfaceIds() const
{
    return orderedSurfaces;
}

UiHandle UiSystem::getRoot() const
{
    return getRoot(defaultSurfaceId);
}

UiHandle UiSystem::getRoot(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UI_INVALID_HANDLE : record->surface.document().getRoot();
}

UiHandle UiSystem::floatingRoot(UiSurfaceId surfaceId)
{
    auto* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_HANDLE;

    auto& document = record->surface.document();
    if (document.getLayerRoot(record->floatingLayer) == UI_INVALID_HANDLE)
    {
        record->floatingLayer = createLayer(surfaceId, "floating-ui", std::numeric_limits<int>::max());
        document.setLayerState(record->floatingLayer, {true, false});
    }
    return document.getLayerRoot(record->floatingLayer);
}

UiLayerId UiSystem::createLayer(const std::string& name, int order)
{
    return createLayer(defaultSurfaceId, name, order);
}

UiLayerId UiSystem::createLayer(UiSurfaceId surfaceId, const std::string& name, int order)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_LAYER;

    record->commandCacheValid = false;
    commandCache.clear();
    return record->surface.document().createLayer(name, order);
}

bool UiSystem::removeLayer(UiLayerId layerId)
{
    return removeLayer(defaultSurfaceId, layerId);
}

bool UiSystem::removeLayer(UiSurfaceId surfaceId, UiLayerId layerId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr || layerId == UI_INVALID_LAYER || layerId == UI_DEFAULT_LAYER)
        return false;

    UiDocument&     document   = record->surface.document();
    UiFocusManager& focusState = record->surface.focusManager();
    UiModalManager& modalState = record->surface.modalManager();
    UiMountManager& mountState = record->surface.mountManager();

    const UiHandle root = document.getLayerRoot(layerId);
    if (root == UI_INVALID_HANDLE)
        return false;

    const std::vector<UiMountId> layerMounts = mountState.mountsInLayer(layerId);
    for (UiMountId mount : layerMounts)
        destroyMount(surfaceId, mount);
    record->surface.bindingManager().unbindSubtree(document, root);
    record->surface.animationManager().cancelSubtree(document, root);
    record->surface.accessibilityManager().clearSubtree(document, root);
    record->surface.dragDropManager().unregisterSubtree(document, root);
    record->surface.navigationGraph().unregisterSubtree(document, root);
    removeTextBindingsRecursive(*record, root);
    const bool removed = document.removeLayer(layerId);
    if (!removed)
        return false;

    record->commandCacheValid = false;
    commandCache.clear();
    mountState.pruneInvalidMounts(document);
    record->surface.dragDropManager().pruneInvalidNodes(document, focusState);
    modalState.pruneInvalidModals(document, focusState);
    focusState.pruneInvalidHandles(document);
    record->surface.inputDispatcher().pruneMissingHandles(document);
    lastEvents.clear();
    return true;
}

bool UiSystem::setLayerOrder(UiLayerId layerId, int order)
{
    return setLayerOrder(defaultSurfaceId, layerId, order);
}

bool UiSystem::setLayerOrder(UiSurfaceId surfaceId, UiLayerId layerId, int order)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const bool changed = record->surface.document().setLayerOrder(layerId, order);
    if (changed)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

bool UiSystem::setLayerState(UiLayerId layerId, const UiLayerState& state)
{
    return setLayerState(defaultSurfaceId, layerId, state);
}

bool UiSystem::setLayerState(UiSurfaceId surfaceId, UiLayerId layerId, const UiLayerState& state)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiDocument&     document   = record->surface.document();
    UiFocusManager& focusState = record->surface.focusManager();
    UiModalManager& modalState = record->surface.modalManager();
    const bool      changed    = document.setLayerState(layerId, state);
    if (changed)
    {
        record->surface.dragDropManager().pruneInvalidNodes(document, focusState);
        record->surface.accessibilityManager().pruneInvalidNodes(document);
        modalState.pruneInvalidModals(document, focusState);
        focusState.pruneInvalidHandles(document);
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

UiHandle UiSystem::getLayerRoot(UiLayerId layerId) const
{
    return getLayerRoot(defaultSurfaceId, layerId);
}

UiHandle UiSystem::getLayerRoot(UiSurfaceId surfaceId, UiLayerId layerId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UI_INVALID_HANDLE : record->surface.document().getLayerRoot(layerId);
}

UiLayerId UiSystem::getDefaultLayer() const
{
    return getDefaultLayer(defaultSurfaceId);
}

UiLayerId UiSystem::getDefaultLayer(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UI_INVALID_LAYER : record->surface.document().getDefaultLayer();
}

UiHandle UiSystem::createNode(UiNodeType type, UiHandle parent)
{
    return createNode(defaultSurfaceId, type, parent);
}

UiHandle UiSystem::createNode(UiSurfaceId surfaceId, UiNodeType type, UiHandle parent)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_HANDLE;

    record->commandCacheValid = false;
    commandCache.clear();
    return record->surface.document().createNode(type, parent);
}

bool UiSystem::removeNode(UiHandle handle)
{
    return removeNode(defaultSurfaceId, handle);
}

bool UiSystem::removeNode(UiSurfaceId surfaceId, UiHandle handle)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiDocument& document = record->surface.document();
    if (!document.canRemoveNode(handle))
        return false;

    UiMountManager& mountState = record->surface.mountManager();
    const UiMountId exactMount = mountState.mountFromRoot(handle);
    if (exactMount != UI_INVALID_MOUNT && exactMount != UI_ROOT_MOUNT)
        return destroyMount(surfaceId, exactMount);

    record->surface.dragDropManager().unregisterSubtree(document, handle);
    record->surface.navigationGraph().unregisterSubtree(document, handle);
    record->surface.animationManager().cancelSubtree(document, handle);
    record->surface.bindingManager().unbindSubtree(document, handle);
    record->surface.accessibilityManager().clearSubtree(document, handle);
    removeTextBindingsRecursive(*record, handle);
    const bool removed = document.removeNode(handle);
    if (!removed)
        return false;

    UiFocusManager& focusState = record->surface.focusManager();
    UiModalManager& modalState = record->surface.modalManager();
    mountState.pruneInvalidMounts(document);
    record->surface.dragDropManager().pruneInvalidNodes(document, focusState);
    record->surface.accessibilityManager().pruneInvalidNodes(document);
    record->surface.inputDispatcher().pruneMissingHandles(document);
    modalState.pruneInvalidModals(document, focusState);
    focusState.pruneInvalidHandles(document);
    record->commandCacheValid = false;
    commandCache.clear();
    lastEvents.clear();
    return true;
}

bool UiSystem::reparentNode(UiHandle handle, UiHandle newParent)
{
    return reparentNode(defaultSurfaceId, handle, newParent);
}

bool UiSystem::reparentNode(UiSurfaceId surfaceId, UiHandle handle, UiHandle newParent)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiDocument& document = record->surface.document();
    const bool  changed  = document.reparentNode(handle, newParent);
    if (changed)
    {
        record->surface.modalManager().pruneInvalidModals(document, record->surface.focusManager());
        record->surface.focusManager().pruneInvalidHandles(document);
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

UiNode* UiSystem::findNode(UiHandle handle)
{
    return findNode(defaultSurfaceId, handle);
}

const UiNode* UiSystem::findNode(UiHandle handle) const
{
    return findNode(defaultSurfaceId, handle);
}

UiNode* UiSystem::findNode(UiSurfaceId surfaceId, UiHandle handle)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : record->surface.document().findNode(handle);
}

const UiNode* UiSystem::findNode(UiSurfaceId surfaceId, UiHandle handle) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : record->surface.document().findNode(handle);
}

bool UiSystem::setLayout(UiHandle handle, const UiLayoutSpec& layout)
{
    return setLayout(defaultSurfaceId, handle, layout);
}

bool UiSystem::setLayout(UiSurfaceId surfaceId, UiHandle handle, const UiLayoutSpec& layout)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const bool changed = record->surface.document().setLayout(handle, layout);
    if (changed)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

bool UiSystem::setTheme(const UiTheme& theme)
{
    return setTheme(defaultSurfaceId, theme);
}

bool UiSystem::setTheme(UiSurfaceId surfaceId, const UiTheme& theme)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    if (record->surface.theme() == theme)
        return true;

    record->surface.setTheme(theme);
    record->surface.document().markAllDirty(UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    record->commandCacheValid = false;
    commandCache.clear();
    return true;
}

const UiTheme& UiSystem::theme() const
{
    return defaultSurfaceRecord().surface.theme();
}

const UiTheme* UiSystem::theme(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.theme();
}

bool UiSystem::setStyle(UiHandle handle, const UiStyle& style)
{
    return setStyle(defaultSurfaceId, handle, style);
}

bool UiSystem::setStyle(UiSurfaceId surfaceId, UiHandle handle, const UiStyle& style)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const bool changed = record->surface.document().setStyle(handle, style);
    if (changed)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

bool UiSystem::setStyleClass(UiHandle handle, const std::string& styleClass)
{
    return setStyleClass(defaultSurfaceId, handle, styleClass);
}

bool UiSystem::setStyleClass(UiSurfaceId surfaceId, UiHandle handle, const std::string& styleClass)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiNode* node = record->surface.document().findNode(handle);
    if (node == nullptr)
        return false;

    UiStyle style      = node->style;
    style.styleClass   = styleClass;
    const bool changed = record->surface.document().setStyle(handle, style);
    if (changed)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

bool UiSystem::setState(UiHandle handle, const UiStateFlags& state)
{
    return setState(defaultSurfaceId, handle, state);
}

bool UiSystem::setState(UiSurfaceId surfaceId, UiHandle handle, const UiStateFlags& state)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiDocument& document = record->surface.document();
    const bool  changed  = document.setState(handle, state);
    if (changed)
    {
        record->surface.modalManager().pruneInvalidModals(document, record->surface.focusManager());
        record->surface.focusManager().pruneInvalidHandles(document);
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

bool UiSystem::setPayload(UiHandle handle, const UiNodePayload& payload)
{
    return setPayload(defaultSurfaceId, handle, payload);
}

bool UiSystem::setPayload(UiSurfaceId surfaceId, UiHandle handle, const UiNodePayload& payload)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const bool changed = record->surface.document().setPayload(handle, payload);
    if (changed)
    {
        record->commandCacheValid = false;
        commandCache.clear();
    }
    return changed;
}

bool UiSystem::setTextFont(UiHandle handle, BitmapFont* font)
{
    return setTextFont(defaultSurfaceId, handle, font);
}

bool UiSystem::setTextFont(UiSurfaceId surfaceId, UiHandle handle, BitmapFont* font)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const UiNode* node = record->surface.document().findNode(handle);
    if (!node || node->type != UiNodeType::Text)
        return false;

    const auto it = record->textBindings.find(handle);
    if (it != record->textBindings.end() && it->second == font)
        return true;

    record->textBindings[handle] = font;
    record->surface.document().markDirty(handle, UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    ++record->textBindingRevision;
    record->commandCacheValid = false;
    commandCache.clear();
    return true;
}

UiDocument& UiSystem::getDocument()
{
    return defaultSurfaceRecord().surface.document();
}

const UiDocument& UiSystem::getDocument() const
{
    return defaultSurfaceRecord().surface.document();
}

UiDocument* UiSystem::findDocument(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.document();
}

const UiDocument* UiSystem::findDocument(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.document();
}

UiAnimationManager& UiSystem::animationManager()
{
    return defaultSurfaceRecord().surface.animationManager();
}

const UiAnimationManager& UiSystem::animationManager() const
{
    return defaultSurfaceRecord().surface.animationManager();
}

UiAnimationManager* UiSystem::animationManager(UiSurfaceId surfaceId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.animationManager();
}

const UiAnimationManager* UiSystem::animationManager(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : &record->surface.animationManager();
}

UiSystem::SurfaceRecord* UiSystem::findSurfaceRecord(UiSurfaceId surfaceId)
{
    const auto it = surfaces.find(surfaceId);
    return it == surfaces.end() ? nullptr : &it->second;
}

const UiSystem::SurfaceRecord* UiSystem::findSurfaceRecord(UiSurfaceId surfaceId) const
{
    const auto it = surfaces.find(surfaceId);
    return it == surfaces.end() ? nullptr : &it->second;
}

UiSystem::SurfaceRecord& UiSystem::defaultSurfaceRecord()
{
    return surfaces.at(defaultSurfaceId);
}

const UiSystem::SurfaceRecord& UiSystem::defaultSurfaceRecord() const
{
    return surfaces.at(defaultSurfaceId);
}

void UiSystem::sortSurfaces()
{
    std::sort(orderedSurfaces.begin(),
              orderedSurfaces.end(),
              [this](UiSurfaceId lhs, UiSurfaceId rhs)
              {
                  const SurfaceRecord* lhsRecord = findSurfaceRecord(lhs);
                  const SurfaceRecord* rhsRecord = findSurfaceRecord(rhs);
                  const int            lhsOrder  = lhsRecord == nullptr ? 0 : lhsRecord->surface.order();
                  const int            rhsOrder  = rhsRecord == nullptr ? 0 : rhsRecord->surface.order();
                  if (lhsOrder != rhsOrder)
                      return lhsOrder < rhsOrder;
                  return lhs < rhs;
              });
}

void UiSystem::recreateDefaultSurface()
{
    UiSurfaceDesc desc;
    desc.name  = "default-screen";
    desc.kind  = UiSurfaceKind::Screen;
    desc.order = 0;
    desc.rect  = {0.0f, 0.0f, 1.0f, 1.0f};

    SurfaceRecord record;
    record.surface.reset(defaultSurfaceId, desc);
    record.surface.document().setSurfaceMetrics(UiSurfaceMetrics(output.width, output.height, record.surface.rect()));
    surfaces.emplace(defaultSurfaceId, std::move(record));
    orderedSurfaces.push_back(defaultSurfaceId);
    sortSurfaces();
}

void UiSystem::removeTextBindingsRecursive(SurfaceRecord& record, UiHandle handle)
{
    const UiNode* node = record.surface.document().findNode(handle);
    if (!node)
        return;

    const std::vector<UiHandle> children = node->children;
    for (UiHandle child : children)
        removeTextBindingsRecursive(record, child);

    const size_t erased = record.textBindings.erase(handle);
    if (erased > 0)
    {
        ++record.textBindingRevision;
        record.commandCacheValid = false;
        commandCache.clear();
    }
}
