#include "RenderCommandExtractor.h"

RenderCommandExtractor::Metrics RenderCommandExtractor::getLastMetrics() const
{
    return lastMetrics;
}

const std::vector<RenderCommand>& RenderCommandExtractor::extract(const RenderExtractionSnapshot& snapshot)
{
    const auto start = std::chrono::steady_clock::now();
    if (cacheInitialised && lastSnapshotContentVersion == snapshot.contentVersion &&
        lastSnapshotVisibilityVersion == snapshot.visibilityVersion &&
        lastSnapshotCameraVersion == snapshot.cameraVersion && lastCameraViewID == snapshot.cameraViewID)
    {
        const auto end                 = std::chrono::steady_clock::now();
        lastMetrics.extractCpuMs       = std::chrono::duration<float, std::milli>(end - start).count();
        lastMetrics.sortCpuMs          = 0.0f;
        lastMetrics.visitedRenderables = 0;
        lastMetrics.totalRenderables   = static_cast<uint32_t>(lastTotalRenderables);
        lastMetrics.visibleRenderables = static_cast<uint32_t>(lastVisibleRenderables);
        lastMetrics.updatedCommands    = 0;
        lastMetrics.cachedCommands     = static_cast<uint32_t>(cachedVisibleCommands.size());
        lastMetrics.sortedThisFrame    = false;
        return cachedVisibleCommands;
    }

    frameStamp += 1;
    int        totalRenderables        = 0;
    int        visibleRenderables      = 0;
    int        updatedCommands         = 0;
    bool       visibilityStatesChanged = false;
    const bool cameraChanged           = cacheInitialised && (lastSnapshotCameraVersion != snapshot.cameraVersion ||
                                                              lastCameraViewID != snapshot.cameraViewID);
    if (cameraChanged)
        sortOrderDirty = true;

    nextOpaqueSlotOrder.clear();
    nextTransparentSlotOrder.clear();
    nextOpaqueSlotOrder.reserve(snapshot.renderables.size());
    nextTransparentSlotOrder.reserve(snapshot.renderables.size());

    for (const RenderableSnapshot& renderable : snapshot.renderables)
    {
        const ssbo_id_type slot = renderable.objectSSBOSlot;

        ++totalRenderables;

        CachedCommandState& cached = commandCache[slot];
        if (!cached.initialised)
            occupiedSlots.push_back(slot);
        cached.lastSeenFrame = frameStamp;

        const bool transparent          = renderable.renderQueue == RenderQueue::Transparent;
        const bool opaque               = !transparent;
        const bool visible              = renderable.visible;
        const bool sortKeyChanged       = !cached.initialised || cached.sortKey != renderable.sortKey;
        const bool depthChanged         = !cached.initialised || cached.cameraDepth != renderable.cameraDepth;
        const bool opacityBucketChanged = !cached.initialised || cached.opaque != opaque;
        const bool needsUpdate =
            !cacheInitialised || !cached.initialised || cached.command.meshID != renderable.meshID ||
            cached.command.firstIndex != 0 || cached.command.indexCount != 0 ||
            cached.command.objectSSBOSlot != renderable.objectSSBOSlot ||
            cached.command.material != renderable.material || cached.command.materialGpu != renderable.materialGpu ||
            cached.command.variantKey != renderable.variantKey ||
            cached.command.renderQueue != renderable.renderQueue ||
            cached.command.submeshMaterials != renderable.submeshMaterials ||
            cached.command.sortKey != renderable.sortKey || cached.command.cameraViewID != snapshot.cameraViewID;

        if (!cached.initialised || cached.visible != visible || opacityBucketChanged)
            visibilityStatesChanged = true;

        if (opacityBucketChanged)
            sortOrderDirty = true;
        if (transparent && depthChanged)
            sortOrderDirty = true;

        cached.visible             = visible;
        cached.opaque              = opaque;
        cached.cameraDepth         = renderable.cameraDepth;
        cached.command.cameraDepth = renderable.cameraDepth;

        if (needsUpdate)
        {
            if (sortKeyChanged)
                sortOrderDirty = true;

            cached.command.meshID           = renderable.meshID;
            cached.command.firstIndex       = 0;
            cached.command.indexCount       = 0;
            cached.command.objectSSBOSlot   = renderable.objectSSBOSlot;
            cached.command.cameraViewID     = snapshot.cameraViewID;
            cached.command.material         = renderable.material;
            cached.command.materialGpu      = renderable.materialGpu;
            cached.command.variantKey       = renderable.variantKey;
            cached.command.renderQueue      = renderable.renderQueue;
            cached.command.submeshMaterials = renderable.submeshMaterials;
            cached.command.sortKey          = renderable.sortKey;
            cached.sortKey                  = renderable.sortKey;
            cached.initialised              = true;
            updatedCommands += 1;
        }

        if (visible)
            ++visibleRenderables;
        if (opaque)
            nextOpaqueSlotOrder.push_back(slot);
        else
            nextTransparentSlotOrder.push_back(slot);
    }

    bool staleEntriesPruned = false;
    {

        size_t write = 0;
        for (size_t read = 0; read < occupiedSlots.size(); ++read)
        {
            const ssbo_id_type slot = occupiedSlots[read];
            if (commandCache[slot].lastSeenFrame == frameStamp)
            {
                occupiedSlots[write++] = slot;
                continue;
            }

            commandCache[slot] = CachedCommandState{};
            staleEntriesPruned = true;
        }
        occupiedSlots.resize(write);

        if (staleEntriesPruned)
            sortOrderDirty = true;
    }
    const bool visibilityChanged =
        !cacheInitialised || updatedCommands > 0 || sortOrderDirty || staleEntriesPruned || visibilityStatesChanged;
    lastMetrics.sortCpuMs       = 0.0f;
    lastMetrics.sortedThisFrame = false;

    if (sortOrderDirty || !cacheInitialised)
    {
        const auto sortStart = std::chrono::steady_clock::now();
        opaqueSlotOrder      = nextOpaqueSlotOrder;
        transparentSlotOrder = nextTransparentSlotOrder;

        // Opaque/masked commands group by queue, variant, material, then mesh.
        // Transparent commands keep conventional back-to-front order with
        // the same state key as a stable secondary ordering.
        std::sort(opaqueSlotOrder.begin(),
                  opaqueSlotOrder.end(),
                  [&](ssbo_id_type lhs, ssbo_id_type rhs)
                  {
                      return commandCache[lhs].sortKey < commandCache[rhs].sortKey;
                  });
        std::sort(transparentSlotOrder.begin(),
                  transparentSlotOrder.end(),
                  [&](ssbo_id_type lhs, ssbo_id_type rhs)
                  {
                      const CachedCommandState& lhsState = commandCache[lhs];
                      const CachedCommandState& rhsState = commandCache[rhs];
                      if (lhsState.cameraDepth != rhsState.cameraDepth)
                          return lhsState.cameraDepth > rhsState.cameraDepth;
                      return lhsState.sortKey < rhsState.sortKey;
                  });
        sortOrderDirty = false;

        const auto sortEnd          = std::chrono::steady_clock::now();
        lastMetrics.sortCpuMs       = std::chrono::duration<float, std::milli>(sortEnd - sortStart).count();
        lastMetrics.sortedThisFrame = !opaqueSlotOrder.empty() || !transparentSlotOrder.empty();
    }

    if (visibilityChanged || !cacheInitialised)
    {
        cachedVisibleCommands.clear();
        cachedVisibleCommands.reserve(opaqueSlotOrder.size() + transparentSlotOrder.size());
        for (ssbo_id_type slot : opaqueSlotOrder)
        {
            if (commandCache[slot].visible)
                cachedVisibleCommands.push_back(commandCache[slot].command);
        }
        for (ssbo_id_type slot : transparentSlotOrder)
        {
            if (commandCache[slot].visible)
                cachedVisibleCommands.push_back(commandCache[slot].command);
        }
    }

    lastTotalRenderables           = totalRenderables;
    lastVisibleRenderables         = visibleRenderables;
    lastSnapshotContentVersion     = snapshot.contentVersion;
    lastSnapshotVisibilityVersion  = snapshot.visibilityVersion;
    lastSnapshotCameraVersion      = snapshot.cameraVersion;
    lastCameraViewID               = snapshot.cameraViewID;
    cacheInitialised               = true;
    const auto end                 = std::chrono::steady_clock::now();
    lastMetrics.extractCpuMs       = std::chrono::duration<float, std::milli>(end - start).count();
    lastMetrics.visitedRenderables = static_cast<uint32_t>(snapshot.renderables.size());
    lastMetrics.totalRenderables   = static_cast<uint32_t>(totalRenderables);
    lastMetrics.visibleRenderables = static_cast<uint32_t>(visibleRenderables);
    lastMetrics.updatedCommands    = static_cast<uint32_t>(updatedCommands);
    lastMetrics.cachedCommands     = static_cast<uint32_t>(cachedVisibleCommands.size());

    return cachedVisibleCommands;
}

int RenderCommandExtractor::getLastTotalRenderables() const
{
    return lastTotalRenderables;
}

int RenderCommandExtractor::getLastVisibleRenderables() const
{
    return lastVisibleRenderables;
}

const std::vector<RenderCommand>& RenderCommandExtractor::getLastCommands() const
{
    return cachedVisibleCommands;
}

void RenderCommandExtractor::reset()
{
    for (ssbo_id_type slot : occupiedSlots)
        commandCache[slot] = CachedCommandState{};

    occupiedSlots.clear();
    opaqueSlotOrder.clear();
    transparentSlotOrder.clear();
    nextOpaqueSlotOrder.clear();
    nextTransparentSlotOrder.clear();
    cachedVisibleCommands.clear();
    frameStamp                    = 0;
    lastSnapshotContentVersion    = 0;
    lastSnapshotVisibilityVersion = 0;
    lastSnapshotCameraVersion     = 0;
    lastCameraViewID              = 0;
    lastTotalRenderables          = 0;
    lastVisibleRenderables        = 0;
    lastMetrics                   = {};
    cacheInitialised              = false;
    sortOrderDirty                = true;
}
