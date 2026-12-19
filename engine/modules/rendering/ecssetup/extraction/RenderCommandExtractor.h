#pragma once

#include <algorithm>
#include <chrono>
#include <vector>

#include "GraphicsConstants.h"
#include "RenderCommand.h"
#include "RenderExtractionSnapshot.h"

class RenderCommandExtractor
{
    public:
    struct Metrics
    {
        float    extractCpuMs       = 0.0f;
        float    sortCpuMs          = 0.0f;
        uint32_t visitedRenderables = 0;
        uint32_t totalRenderables   = 0;
        uint32_t visibleRenderables = 0;
        uint32_t updatedCommands    = 0;
        uint32_t cachedCommands     = 0;
        bool     sortedThisFrame    = false;
    };

    Metrics getLastMetrics() const;

    const std::vector<RenderCommand>& extract(const RenderExtractionSnapshot& snapshot);

    int getLastTotalRenderables() const;
    int getLastVisibleRenderables() const;

    const std::vector<RenderCommand>& getLastCommands() const;

    void reset();

    private:
    struct CachedCommandState
    {
        RenderCommand command;
        uint64_t      sortKey       = 0;
        uint64_t      lastSeenFrame = 0;
        float         cameraDepth   = 0.0f;
        bool          visible       = false;
        bool          opaque        = true;
        bool          initialised   = false;
    };

    int     lastTotalRenderables   = 0;
    int     lastVisibleRenderables = 0;
    Metrics lastMetrics;
    // Flat cache indexed by SSBO slot — O(1) access, contiguous memory, no hash overhead.
    // Sized to MAX_RENDERABLE_OBJECTS; stale entries detected via frame-stamp, pruned via occupiedSlots.
    std::vector<CachedCommandState> commandCache =
        std::vector<CachedCommandState>(GraphicsConstants::MAX_RENDERABLE_OBJECTS);
    std::vector<ssbo_id_type>  occupiedSlots;
    std::vector<ssbo_id_type>  opaqueSlotOrder;
    std::vector<ssbo_id_type>  transparentSlotOrder;
    std::vector<ssbo_id_type>  nextOpaqueSlotOrder;
    std::vector<ssbo_id_type>  nextTransparentSlotOrder;
    std::vector<RenderCommand> cachedVisibleCommands;
    uint64_t                   frameStamp                    = 0;
    uint64_t                   lastSnapshotContentVersion    = 0;
    uint64_t                   lastSnapshotVisibilityVersion = 0;
    uint64_t                   lastSnapshotCameraVersion     = 0;
    view_id_type               lastCameraViewID              = 0;
    bool                       cacheInitialised              = false;
    bool                       sortOrderDirty                = true;
};
