#include "UiSystem.h"

#include <algorithm>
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

    const auto fontIt = record->textBindings.find(handle);
    if (fontIt == record->textBindings.end() || fontIt->second == nullptr)
        return false;

    UiTextData      data = std::get<UiTextData>(node->payload);
    UiComputedStyle computedStyle;
    if (record->surface.theme().resolveNodeStyle(node->style, node->state, computedStyle) &&
        computedStyle.hasTypography)
    {
        if (!computedStyle.typography.fontAsset.empty())
            data.fontAsset = computedStyle.typography.fontAsset;
        data.scale = computedStyle.typography.scale;
    }

    const float maxWidth = data.wrapMode == UiTextWrapMode::Word ? node->computedLayout.bounds.width : 0.0f;
    outMeasurement       = GlyphLayoutEngine::measureUiText(*fontIt->second,
                                                            data.text,
                                                            data.scale,
                                                            maxWidth,
                                                            data.wrapMode,
                                                            data.maxLines,
                                                            data.lineHeight,
                                                            data.letterSpacing);
    return true;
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

    document.setViewportSize(1.0f, 1.0f);

    record->lastMetrics           = {};
    record->lastMetrics.nodeCount = static_cast<uint32_t>(document.getNodeCount());

    if (hasFlag(document.getDirtyFlags(), UiDirtyFlags::Layout))
    {
        UiDocument::UiTextMeasureCallback textMeasure =
            [&record, &document](UiHandle handle, const UiTextData& data, UiTextMeasurement& outMeasurement)
        {
            const UiNode* node = document.findNode(handle);
            if (node == nullptr || node->type != UiNodeType::Text)
                return false;

            const auto fontIt = record->textBindings.find(handle);
            if (fontIt == record->textBindings.end() || fontIt->second == nullptr)
                return false;

            outMeasurement = GlyphLayoutEngine::measureUiText(*fontIt->second,
                                                              data.text,
                                                              data.scale,
                                                              0.0f,
                                                              data.wrapMode,
                                                              data.maxLines,
                                                              data.lineHeight,
                                                              data.letterSpacing);
            return true;
        };

        const auto start = std::chrono::steady_clock::now();
        document.updateLayout(1.0f, 1.0f, textMeasure, &surface.theme());
        const auto end               = std::chrono::steady_clock::now();
        record->lastMetrics.layoutMs = std::chrono::duration<float, std::milli>(end - start).count();
    }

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
        record->cachedTextBindingRevision == record->textBindingRevision &&
        record->cachedViewportWidth == viewportWidth && record->cachedViewportHeight == viewportHeight)
    {
        record->lastMetrics.commandCacheHit = 1;
        record->lastMetrics.commandCount    = static_cast<uint32_t>(record->commandCache.commands.size());
        record->lastMetrics.vertexCount     = static_cast<uint32_t>(record->commandCache.vertices.size());
        record->lastMetrics.indexCount      = static_cast<uint32_t>(record->commandCache.indices.size());
        return record->commandCache;
    }

    const auto commandStart = std::chrono::steady_clock::now();
    gts::ui::detail::buildUiCommandBuffer(
        record->commandCache, document.getVisualList(), resources, record->textBindings, viewportWidth, viewportHeight);
    const auto commandEnd              = std::chrono::steady_clock::now();
    record->lastMetrics.commandBuildMs = std::chrono::duration<float, std::milli>(commandEnd - commandStart).count();
    record->lastMetrics.commandCount   = static_cast<uint32_t>(record->commandCache.commands.size());
    record->lastMetrics.vertexCount    = static_cast<uint32_t>(record->commandCache.vertices.size());
    record->lastMetrics.indexCount     = static_cast<uint32_t>(record->commandCache.indices.size());

    record->commandCacheValid         = true;
    record->cachedDocumentRevision    = documentRevision;
    record->cachedTextBindingRevision = record->textBindingRevision;
    record->cachedViewportWidth       = viewportWidth;
    record->cachedViewportHeight      = viewportHeight;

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
