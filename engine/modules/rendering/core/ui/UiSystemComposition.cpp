#include "UiSystem.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

namespace
{
    UiMountDesc mountDescFromMount(const UiMount* mount)
    {
        UiMountDesc desc;
        if (mount == nullptr)
            return desc;

        desc.name                   = mount->name;
        desc.attachment.layer       = mount->layer;
        desc.attachment.parentMount = mount->parentMount;
        desc.attachment.parentNode  = mount->parentNode;
        return desc;
    }

} // namespace

UiMountId UiSystem::createMount(const UiMountDesc& desc)
{
    return createMount(defaultSurfaceId, desc);
}

UiMountId UiSystem::createMount(UiSurfaceId surfaceId, const UiMountDesc& desc)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return UI_INVALID_MOUNT;

    record->commandCacheValid = false;
    commandCache.clear();
    return record->surface.mountManager().createMount(record->surface.document(), desc);
}

bool UiSystem::destroyMount(UiMountId mountId)
{
    return destroyMount(defaultSurfaceId, mountId);
}

bool UiSystem::destroyMount(UiSurfaceId surfaceId, UiMountId mountId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiDocument&     document   = record->surface.document();
    UiMountManager& mountState = record->surface.mountManager();
    const UiHandle  root       = mountState.rootForMount(mountId);
    if (root == UI_INVALID_HANDLE || root == document.getDocumentRoot())
        return false;

    uiAssetRuntime.unregisterConsumersForMount(surfaceId, mountId);
    destroyCompositionRecordsForMount(surfaceId, mountId);
    record->surface.bindingManager().unbindSubtree(document, root);
    record->surface.animationManager().cancelSubtree(document, root);
    record->surface.accessibilityManager().clearSubtree(document, root);
    record->surface.dragDropManager().unregisterSubtree(document, root);
    record->surface.navigationGraph().unregisterSubtree(document, root);
    removeTextBindingsRecursive(*record, root);
    const bool destroyed =
        mountState.destroyMount(document, record->surface.focusManager(), record->surface.modalManager(), mountId);
    if (!destroyed)
        return false;

    record->commandCacheValid = false;
    commandCache.clear();
    record->surface.inputDispatcher().pruneMissingHandles(document);
    record->surface.dragDropManager().pruneInvalidNodes(document, record->surface.focusManager());
    record->surface.accessibilityManager().pruneInvalidNodes(document);
    record->surface.modalManager().pruneInvalidModals(document, record->surface.focusManager());
    record->surface.focusManager().pruneInvalidHandles(document);
    lastEvents.clear();
    return true;
}

bool UiSystem::attachMount(UiMountId mountId, const UiMountAttachment& attachment)
{
    return attachMount(defaultSurfaceId, mountId, attachment);
}

bool UiSystem::attachMount(UiSurfaceId surfaceId, UiMountId mountId, const UiMountAttachment& attachment)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    UiDocument& document = record->surface.document();
    const bool  attached = record->surface.mountManager().attachMount(document, mountId, attachment);
    if (attached)
    {
        record->commandCacheValid = false;
        commandCache.clear();
        record->surface.modalManager().pruneInvalidModals(document, record->surface.focusManager());
        record->surface.focusManager().pruneInvalidHandles(document);
    }
    return attached;
}

bool UiSystem::detachMount(UiMountId mountId)
{
    return detachMount(defaultSurfaceId, mountId);
}

bool UiSystem::detachMount(UiSurfaceId surfaceId, UiMountId mountId)
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    return attachMount(
        surfaceId,
        mountId,
        UiMountAttachment{.layer = record->surface.document().getDefaultLayer(), .parentMount = UI_ROOT_MOUNT});
}

UiMount* UiSystem::findMount(UiMountId mountId)
{
    return findMount(defaultSurfaceId, mountId);
}

const UiMount* UiSystem::findMount(UiMountId mountId) const
{
    return findMount(defaultSurfaceId, mountId);
}

UiMount* UiSystem::findMount(UiSurfaceId surfaceId, UiMountId mountId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : record->surface.mountManager().findMount(mountId);
}

const UiMount* UiSystem::findMount(UiSurfaceId surfaceId, UiMountId mountId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? nullptr : record->surface.mountManager().findMount(mountId);
}

UiMountId UiSystem::mountFromNode(UiHandle handle) const
{
    return mountFromNode(defaultSurfaceId, handle);
}

UiMountId UiSystem::mountFromNode(UiSurfaceId surfaceId, UiHandle handle) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UI_INVALID_MOUNT
                             : record->surface.mountManager().mountFromNode(record->surface.document(), handle);
}

UiMountId UiSystem::rootMount() const
{
    return rootMount(defaultSurfaceId);
}

UiMountId UiSystem::rootMount(UiSurfaceId surfaceId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UI_INVALID_MOUNT : record->surface.mountManager().rootMount();
}

UiHandle UiSystem::mountRoot(UiMountId mountId) const
{
    return mountRoot(defaultSurfaceId, mountId);
}

UiHandle UiSystem::mountRoot(UiSurfaceId surfaceId, UiMountId mountId) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    return record == nullptr ? UI_INVALID_HANDLE : record->surface.mountManager().rootForMount(mountId);
}

UiCompositionId UiSystem::mountComposition(std::unique_ptr<UiComposition> composition, const UiMountDesc& desc)
{
    return mountComposition(defaultSurfaceId, std::move(composition), desc);
}

UiCompositionId
UiSystem::mountComposition(UiSurfaceId surfaceId, std::unique_ptr<UiComposition> composition, const UiMountDesc& desc)
{
    if (!composition)
        return UI_INVALID_COMPOSITION;

    const UiMountId mount = createMount(surfaceId, desc);
    if (mount == UI_INVALID_MOUNT)
        return UI_INVALID_COMPOSITION;

    const UiCompositionId compositionId = attachComposition(surfaceId, mount, std::move(composition));
    if (compositionId == UI_INVALID_COMPOSITION)
        destroyMount(surfaceId, mount);

    return compositionId;
}

UiCompositionId UiSystem::attachComposition(UiMountId mountId, std::unique_ptr<UiComposition> composition)
{
    return attachComposition(defaultSurfaceId, mountId, std::move(composition));
}

UiCompositionId
UiSystem::attachComposition(UiSurfaceId surfaceId, UiMountId mountId, std::unique_ptr<UiComposition> composition)
{
    if (!composition || findMount(surfaceId, mountId) == nullptr)
        return UI_INVALID_COMPOSITION;

    const uint64_t key = mountCompositionKey(surfaceId, mountId);
    if (mountToComposition.find(key) != mountToComposition.end())
        return UI_INVALID_COMPOSITION;

    MountedComposition record;
    record.id          = nextCompositionId++;
    record.surface     = surfaceId;
    record.mount       = mountId;
    record.composition = std::move(composition);

    const UiCompositionId id = record.id;
    compositions.emplace(id, std::move(record));
    mountToComposition[key] = id;

    UiCompositionContext context = makeCompositionContext(surfaceId, mountId);
    compositions.at(id).composition->build(context);
    if (SurfaceRecord* surface = findSurfaceRecord(surfaceId))
    {
        surface->commandCacheValid = false;
        commandCache.clear();
    }
    return id;
}

bool UiSystem::updateComposition(UiCompositionId compositionId)
{
    auto it = compositions.find(compositionId);
    if (it == compositions.end() || it->second.composition == nullptr)
        return false;

    UiCompositionContext context = makeCompositionContext(it->second.surface, it->second.mount);
    if (context.root == UI_INVALID_HANDLE)
        return false;

    it->second.composition->update(context);
    return true;
}

void UiSystem::updateCompositions()
{
    std::vector<UiCompositionId> ids;
    ids.reserve(compositions.size());
    for (const auto& [id, record] : compositions)
        ids.push_back(id);
    std::sort(ids.begin(), ids.end());

    for (UiCompositionId id : ids)
        updateComposition(id);
}

bool UiSystem::rebuildComposition(UiCompositionId compositionId)
{
    auto it = compositions.find(compositionId);
    if (it == compositions.end() || it->second.composition == nullptr)
        return false;

    UiCompositionContext context = makeCompositionContext(it->second.surface, it->second.mount);
    if (context.root == UI_INVALID_HANDLE)
        return false;

    it->second.composition->destroy(context);
    it->second.composition->build(context);
    if (SurfaceRecord* surface = findSurfaceRecord(it->second.surface))
    {
        surface->commandCacheValid = false;
        commandCache.clear();
    }
    return true;
}

bool UiSystem::destroyComposition(UiCompositionId compositionId)
{
    auto it = compositions.find(compositionId);
    if (it == compositions.end())
        return false;

    const UiSurfaceId              surfaceId   = it->second.surface;
    const UiMountId                mount       = it->second.mount;
    std::unique_ptr<UiComposition> composition = std::move(it->second.composition);
    mountToComposition.erase(mountCompositionKey(surfaceId, mount));
    compositions.erase(it);

    if (composition != nullptr)
    {
        UiCompositionContext context = makeCompositionContext(surfaceId, mount);
        composition->destroy(context);
    }

    return destroyMount(surfaceId, mount);
}

UiComposition* UiSystem::findComposition(UiCompositionId compositionId)
{
    const auto it = compositions.find(compositionId);
    return it == compositions.end() ? nullptr : it->second.composition.get();
}

const UiComposition* UiSystem::findComposition(UiCompositionId compositionId) const
{
    const auto it = compositions.find(compositionId);
    return it == compositions.end() ? nullptr : it->second.composition.get();
}

UiCompositionId UiSystem::compositionFromMount(UiMountId mountId) const
{
    return compositionFromMount(defaultSurfaceId, mountId);
}

UiCompositionId UiSystem::compositionFromMount(UiSurfaceId surfaceId, UiMountId mountId) const
{
    const auto it = mountToComposition.find(mountCompositionKey(surfaceId, mountId));
    return it == mountToComposition.end() ? UI_INVALID_COMPOSITION : it->second;
}

UiMountId UiSystem::compositionMount(UiCompositionId compositionId) const
{
    const auto it = compositions.find(compositionId);
    return it == compositions.end() ? UI_INVALID_MOUNT : it->second.mount;
}

UiSurfaceId UiSystem::compositionSurface(UiCompositionId compositionId) const
{
    const auto it = compositions.find(compositionId);
    return it == compositions.end() ? UI_INVALID_SURFACE : it->second.surface;
}

UiSerializedLoadResult UiSystem::instantiateUiAsset(const UiSerializedAsset&            asset,
                                                    UiMountId                           mountId,
                                                    const IUiSerializedBindingResolver* bindingResolver)
{
    return instantiateUiAsset(defaultSurfaceId, asset, mountId, bindingResolver);
}

UiSerializedLoadResult UiSystem::instantiateUiAsset(UiSurfaceId                         surfaceId,
                                                    const UiSerializedAsset&            asset,
                                                    UiMountId                           mountId,
                                                    const IUiSerializedBindingResolver* bindingResolver)
{
    const UiTheme*         activeTheme = theme(surfaceId);
    UiSerializedLoadResult result      = UiSerializationRuntime::instantiate(
        *this, surfaceId, mountId, asset, bindingResolver, activeTheme, &widgetAssetRegistry);
    if (result.success)
    {
        UiAssetConsumerDesc consumer;
        consumer.id              = uiSerializedAssetConsumerId(asset, surfaceId, mountId);
        consumer.kind            = UiAssetConsumerKind::SerializedUi;
        consumer.surface         = surfaceId;
        consumer.mount           = mountId;
        consumer.mountDesc       = mountDescFromMount(findMount(surfaceId, mountId));
        consumer.bindingResolver = bindingResolver;

        // A caller can pass either the registered definition, its original value, or an unrelated inline tree.
        const auto* record = asset.id.empty() ? nullptr : uiAssetRuntime.findAsset({UiAssetType::SerializedUi, asset.id});
        if (record && record->serializedAsset &&
            (&asset == &*record->serializedAsset ||
             serializeUiSerializedAsset(asset) == serializeUiSerializedAsset(*record->serializedAsset)))
            consumer.serializedAssetId = asset.id;
        else
            consumer.serializedAsset = asset;
        uiAssetRuntime.trackConsumer(consumer, &result);
    }
    return result;
}

UiWidgetAssetRegistry& UiSystem::widgetAssets()
{
    return widgetAssetRegistry;
}

const UiWidgetAssetRegistry& UiSystem::widgetAssets() const
{
    return widgetAssetRegistry;
}

UiAssetRuntime& UiSystem::uiAssets()
{
    return uiAssetRuntime;
}

const UiAssetRuntime& UiSystem::uiAssets() const
{
    return uiAssetRuntime;
}

UiAssetReloadResult UiSystem::processUiAssetReloads()
{
    return uiAssetRuntime.processReloads(*this);
}

UiPackageRuntime& UiSystem::packages()
{
    return packageRuntime;
}

const UiPackageRuntime& UiSystem::packages() const
{
    return packageRuntime;
}

UiLocalizationRuntime& UiSystem::localization()
{
    return localizationRuntime;
}

const UiLocalizationRuntime& UiSystem::localization() const
{
    return localizationRuntime;
}

bool UiSystem::setLocale(std::string_view locale)
{
    const UiLocaleId parsed = parseUiLocaleId(locale);
    if (parsed.tag.empty())
        return false;
    localizationRuntime.setLocale(parsed);
    return true;
}

UiLocaleId UiSystem::locale() const
{
    return localizationRuntime.locale();
}

UiLocalizedString UiSystem::localize(const UiLocalizedTextRef& ref, const UiLocalizationScope& scope) const
{
    return localizationRuntime.resolve(ref, scope);
}

UiSerializedLoadResult UiSystem::instantiateWidgetAsset(const UiWidgetAssetInstanceDesc&    desc,
                                                        UiMountId                           mountId,
                                                        const IUiSerializedBindingResolver* bindingResolver)
{
    return instantiateWidgetAsset(defaultSurfaceId, desc, mountId, bindingResolver);
}

UiSerializedLoadResult UiSystem::instantiateWidgetAsset(UiSurfaceId                         surfaceId,
                                                        const UiWidgetAssetInstanceDesc&    desc,
                                                        UiMountId                           mountId,
                                                        const IUiSerializedBindingResolver* bindingResolver)
{
    UiSerializedLoadResult result =
        widgetAssetRegistry.instantiate(*this, surfaceId, mountId, desc, bindingResolver, theme(surfaceId));
    if (result.success)
    {
        UiAssetConsumerDesc consumer;
        consumer.id              = uiWidgetAssetConsumerId(desc, surfaceId, mountId);
        consumer.kind            = UiAssetConsumerKind::WidgetAsset;
        consumer.surface         = surfaceId;
        consumer.mount           = mountId;
        consumer.mountDesc       = mountDescFromMount(findMount(surfaceId, mountId));
        consumer.widgetAsset     = desc;
        consumer.bindingResolver = bindingResolver;
        uiAssetRuntime.trackConsumer(consumer, &result);
    }
    return result;
}

uint64_t UiSystem::mountCompositionKey(UiSurfaceId surfaceId, UiMountId mountId)
{
    return (static_cast<uint64_t>(surfaceId) << 32u) | static_cast<uint64_t>(mountId);
}

UiCompositionContext UiSystem::makeCompositionContext(UiSurfaceId surfaceId, UiMountId mountId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
    {
        return UiCompositionContext{.ui        = *this,
                                    .document  = defaultSurfaceRecord().surface.document(),
                                    .resources = resources,
                                    .surface   = UI_INVALID_SURFACE,
                                    .mount     = UI_INVALID_MOUNT,
                                    .root      = UI_INVALID_HANDLE};
    }

    return UiCompositionContext{.ui        = *this,
                                .document  = record->surface.document(),
                                .resources = resources,
                                .surface   = surfaceId,
                                .mount     = mountId,
                                .root      = record->surface.mountManager().rootForMount(mountId)};
}

void UiSystem::destroyCompositionRecordsForMount(UiSurfaceId surfaceId, UiMountId mountId)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return;

    const UiMount* mount = record->surface.mountManager().findMount(mountId);
    if (mount == nullptr)
        return;

    const std::vector<UiMountId> children = mount->childMounts;
    for (UiMountId child : children)
        destroyCompositionRecordsForMount(surfaceId, child);

    const uint64_t key     = mountCompositionKey(surfaceId, mountId);
    const auto     ownerIt = mountToComposition.find(key);
    if (ownerIt == mountToComposition.end())
        return;

    const UiCompositionId          compositionId = ownerIt->second;
    auto                           compositionIt = compositions.find(compositionId);
    std::unique_ptr<UiComposition> composition;
    if (compositionIt != compositions.end())
    {
        composition = std::move(compositionIt->second.composition);
        compositions.erase(compositionIt);
    }

    mountToComposition.erase(ownerIt);

    if (composition != nullptr)
    {
        UiCompositionContext context = makeCompositionContext(surfaceId, mountId);
        composition->destroy(context);
    }
}

void UiSystem::destroyCompositionRecordsForSurface(UiSurfaceId surfaceId)
{
    std::vector<UiCompositionId> ids;
    for (const auto& [id, record] : compositions)
    {
        if (record.surface == surfaceId)
            ids.push_back(id);
    }

    std::sort(ids.begin(), ids.end());
    for (UiCompositionId id : ids)
    {
        auto it = compositions.find(id);
        if (it == compositions.end())
            continue;

        const UiMountId                mount       = it->second.mount;
        std::unique_ptr<UiComposition> composition = std::move(it->second.composition);
        mountToComposition.erase(mountCompositionKey(surfaceId, mount));
        compositions.erase(it);

        if (composition != nullptr)
        {
            UiCompositionContext context = makeCompositionContext(surfaceId, mount);
            composition->destroy(context);
        }
    }
}

void UiSystem::destroyAllCompositionRecords()
{
    std::vector<MountedComposition> records;
    records.reserve(compositions.size());
    for (auto& [id, record] : compositions)
    {
        records.push_back(MountedComposition{record.id, record.surface, record.mount, std::move(record.composition)});
    }

    compositions.clear();
    mountToComposition.clear();

    for (MountedComposition& record : records)
    {
        if (record.composition == nullptr)
            continue;

        UiCompositionContext context = makeCompositionContext(record.surface, record.mount);
        record.composition->destroy(context);
    }
}
