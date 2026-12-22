#include "UiSystem.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

#include <chrono>

#include "GlyphLayoutEngine.h"
#include "UiRenderResolver.h"

UiSystem::Metrics UiSystem::getLastMetrics() const
{
    return lastMetrics;
}

bool UiSystem::measureText(UiHandle handle, UiTextMeasurement& outMeasurement) const
{
    return measureText(defaultSurfaceId, handle, outMeasurement);
}

bool UiSystem::measureText(UiSurfaceId surfaceId, UiHandle handle, UiTextMeasurement& outMeasurement) const
{
    const SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return false;

    const UiDocument& document = record->surface.document();
    const UiNode*     node     = document.findNode(handle);
    if (node == nullptr || node->type != UiNodeType::Text)
        return false;

    const auto data = document.resolveTextData(*node, &record->surface.theme());
    return measureBoundText(*record, handle, data, node->computedLayout.bounds.width, outMeasurement);
}

bool UiSystem::measureBoundText(const SurfaceRecord& record,
                                UiHandle             handle,
                                const UiTextData&    data,
                                float                maxWidth,
                                UiTextMeasurement&   measurement)
{
    const auto font = record.textBindings.find(handle);
    if (font == record.textBindings.end() || !font->second)
        return false;

    const UiVec2 scale = record.surface.document().textScale(data);
    measurement        = GlyphLayoutEngine::measureUiText(*font->second,
                                                          data.text,
                                                          scale.x,
                                                          maxWidth,
                                                          data.wrapMode,
                                                          data.maxLines,
                                                          data.lineHeight,
                                                          data.letterSpacing,
                                                          scale.y);
    return true;
}

void UiSystem::updateSurfaceLayout(SurfaceRecord& record, int viewportWidth, int viewportHeight)
{
    UiSurface&  surface  = record.surface;
    UiDocument& document = surface.document();
    if (viewportWidth > 0 && viewportHeight > 0)
    {
        const UiRect& rect = surface.rect();
        record.pixelWidth  = std::max(1, static_cast<int>(std::lround(viewportWidth * rect.width)));
        record.pixelHeight = std::max(1, static_cast<int>(std::lround(viewportHeight * rect.height)));
    }
    document.setViewportSize(1.0f, 1.0f);
    document.setSurfacePixelSize(record.pixelWidth, record.pixelHeight);
    if (!hasFlag(document.getDirtyFlags(), UiDirtyFlags::Layout))
        return;

    const auto start = std::chrono::steady_clock::now();
    bool wrapToBounds = false;
    bool needsWrap = false;

    const UiDocument::UiTextMeasureCallback measure =
        [&](UiHandle handle, const UiTextData& data, UiTextMeasurement& measurement)
    {
        float width = 0.0f;
        if (data.wrapMode == UiTextWrapMode::Word && data.maxLines != 1)
        {
            const UiNode& node       = *document.findNode(handle);
            const auto    heightUnit = node.layout.constraints.preferredHeight.unit;
            if (heightUnit == UiLayoutUnit::Content ||
                (heightUnit == UiLayoutUnit::Auto && node.layout.heightMode == UiSizeMode::Fixed &&
                 node.layout.fixedHeight == 0.0f))
            {
                needsWrap = true;
                if (wrapToBounds)
                    width = node.computedLayout.bounds.width;
            }
        }
        return measureBoundText(record, handle, data, width, measurement);
    };

    document.updateLayout(1.0f, 1.0f, measure, &surface.theme());
    if (needsWrap)
    {
        // Content height depends on the width assigned by the parent during arrangement.
        wrapToBounds = true;
        document.updateLayout(1.0f, 1.0f, measure, &surface.theme());
    }
    record.pendingLayoutMs +=
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
}

UiCommandBuffer UiSystem::extractCommands(int viewportWidth, int viewportHeight)
{
    return extractCommandsRef(viewportWidth, viewportHeight);
}

const UiCommandBuffer& UiSystem::extractCommandsRef(int viewportWidth, int viewportHeight)
{
    commandCache.clear();
    lastMetrics = {};
    if (!enabled)
        return emptyCommandBuffer;

    for (UiSurfaceId surfaceId : orderedSurfaces)
    {
        SurfaceRecord* record = findSurfaceRecord(surfaceId);
        if (record == nullptr || !record->surface.participatesInRendering())
            continue;

        const UiCommandBuffer& surfaceBuffer = extractSurfaceCommandsRef(surfaceId, viewportWidth, viewportHeight);
        appendSurfaceCommands(commandCache, surfaceBuffer, record->surface.rect());

        lastMetrics.layoutMs += record->lastMetrics.layoutMs;
        lastMetrics.visualMs += record->lastMetrics.visualMs;
        lastMetrics.commandBuildMs += record->lastMetrics.commandBuildMs;
        lastMetrics.nodeCount += record->lastMetrics.nodeCount;
        lastMetrics.primitiveCount += record->lastMetrics.primitiveCount;
        lastMetrics.commandCacheHit += record->lastMetrics.commandCacheHit;
    }

    lastMetrics.commandCount = static_cast<uint32_t>(commandCache.commands.size());
    lastMetrics.vertexCount  = static_cast<uint32_t>(commandCache.vertices.size());
    lastMetrics.indexCount   = static_cast<uint32_t>(commandCache.indices.size());
    return commandCache;
}

const UiCommandBuffer& UiSystem::extractSurfaceCommandsRef(UiSurfaceId surfaceId, int viewportWidth, int viewportHeight)
{
    SurfaceRecord* record = findSurfaceRecord(surfaceId);
    if (record == nullptr)
        return emptyCommandBuffer;

    UiSurface&  surface  = record->surface;
    UiDocument& document = surface.document();
    if (!enabled || !surface.participatesInRendering())
    {
        record->lastMetrics           = {};
        record->lastMetrics.nodeCount = static_cast<uint32_t>(document.getNodeCount());
        return emptyCommandBuffer;
    }

    record->lastMetrics           = {};
    record->lastMetrics.nodeCount = static_cast<uint32_t>(document.getNodeCount());
    updateSurfaceLayout(*record, viewportWidth, viewportHeight);
    record->lastMetrics.layoutMs = std::exchange(record->pendingLayoutMs, 0.0f);

    if (hasFlag(document.getDirtyFlags(), UiDirtyFlags::Visual))
    {
        const auto start = std::chrono::steady_clock::now();
        document.rebuildVisualList(&surface.theme());
        const auto end               = std::chrono::steady_clock::now();
        record->lastMetrics.visualMs = std::chrono::duration<float, std::milli>(end - start).count();
    }

    record->lastMetrics.primitiveCount = static_cast<uint32_t>(document.getVisualList().primitives.size());

    const uint64_t documentRevision = document.getVisualRevision();
    if (record->commandCacheValid && record->cachedDocumentRevision == documentRevision &&
        record->cachedTextBindingRevision == record->textBindingRevision)
    {
        record->lastMetrics.commandCacheHit = 1;
        record->lastMetrics.commandCount    = static_cast<uint32_t>(record->commandCache.commands.size());
        record->lastMetrics.vertexCount     = static_cast<uint32_t>(record->commandCache.vertices.size());
        record->lastMetrics.indexCount      = static_cast<uint32_t>(record->commandCache.indices.size());
        return record->commandCache;
    }

    const auto commandStart = std::chrono::steady_clock::now();
    gts::ui::detail::buildUiCommandBuffer(record->commandCache,
                                          document.getVisualList(),
                                          resources,
                                          record->textBindings,
                                          record->pixelWidth,
                                          record->pixelHeight);
    const auto commandEnd              = std::chrono::steady_clock::now();
    record->lastMetrics.commandBuildMs = std::chrono::duration<float, std::milli>(commandEnd - commandStart).count();
    record->lastMetrics.commandCount   = static_cast<uint32_t>(record->commandCache.commands.size());
    record->lastMetrics.vertexCount    = static_cast<uint32_t>(record->commandCache.vertices.size());
    record->lastMetrics.indexCount     = static_cast<uint32_t>(record->commandCache.indices.size());

    record->commandCacheValid         = true;
    record->cachedDocumentRevision    = documentRevision;
    record->cachedTextBindingRevision = record->textBindingRevision;

    return record->commandCache;
}

void UiSystem::appendSurfaceCommands(UiCommandBuffer&       destination,
                                     const UiCommandBuffer& source,
                                     const UiRect&          surfaceRect) const
{
    if (source.empty())
        return;

    const uint32_t vertexBase = static_cast<uint32_t>(destination.vertices.size());
    const uint32_t indexBase  = static_cast<uint32_t>(destination.indices.size());

    destination.vertices.reserve(destination.vertices.size() + source.vertices.size());
    for (UiVertex vertex : source.vertices)
    {
        vertex.pos.x = surfaceRect.x + vertex.pos.x * surfaceRect.width;
        vertex.pos.y = surfaceRect.y + vertex.pos.y * surfaceRect.height;
        destination.vertices.push_back(vertex);
    }

    destination.indices.reserve(destination.indices.size() + source.indices.size());
    for (uint32_t index : source.indices)
        destination.indices.push_back(vertexBase + index);

    destination.commands.reserve(destination.commands.size() + source.commands.size());
    for (UiDrawCommand command : source.commands)
    {
        command.indexOffset += indexBase;
        destination.commands.push_back(command);
    }
}
