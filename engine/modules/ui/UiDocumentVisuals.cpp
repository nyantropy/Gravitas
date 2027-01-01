#include "UiDocument.h"

#include <variant>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "UiNodeQueries.h"

namespace
{
    UiRect circleBounds(const UiNode& node, const UiSurfaceMetrics& metrics)
    {
        const auto bounds = node.computedLayout.bounds;
        if (!std::get<UiCircleData>(node.payload).fitInside)
            return bounds;

        const float diameter = std::min(bounds.width * metrics.pixelWidth(), bounds.height * metrics.pixelHeight());
        const float width    = metrics.normalizedWidth(diameter);
        const float height   = metrics.normalizedHeight(diameter);
        return {bounds.x + (bounds.width - width) * 0.5f, bounds.y + (bounds.height - height) * 0.5f, width, height};
    }
} // namespace

void UiDocument::rebuildVisualList(const UiTheme* theme)
{
    visualList.primitives.clear();
    const UiRect rootClip = nodes[rootHandle].computedLayout.clipRect;
    rebuildVisualRecursive(rootHandle, true, rootClip, theme);

    dirtyFlags =
        static_cast<UiDirtyFlags>(static_cast<uint8_t>(dirtyFlags) & ~static_cast<uint8_t>(UiDirtyFlags::Visual));
}

UiHandle UiDocument::hitTest(float x, float y) const
{
    return hitTestRecursive(rootHandle, x, y, true);
}

UiHandle UiDocument::hitTestLayer(UiLayerId layerId, float x, float y) const
{
    const UiHandle layerRoot = getLayerRoot(layerId);
    if (layerRoot == UI_INVALID_HANDLE)
        return UI_INVALID_HANDLE;

    return hitTestRecursive(layerRoot, x, y, true);
}

UiHandle UiDocument::hitTestRecursive(UiHandle handle, float x, float y, bool parentVisible) const
{
    const auto it = nodes.find(handle);
    if (it == nodes.end())
        return UI_INVALID_HANDLE;

    const UiNode& node    = it->second;
    const bool    visible = parentVisible && node.isVisible();
    if (!visible || !node.state.enabled)
        return UI_INVALID_HANDLE;

    if (node.layout.clipMode == UiClipMode::ClipChildren &&
        !gts::ui::detail::containsUiPoint(node.computedLayout.clipRect, x, y))
    {
        return UI_INVALID_HANDLE;
    }

    for (auto childIt = node.children.rbegin(); childIt != node.children.rend(); ++childIt)
    {
        const UiHandle hit = hitTestRecursive(*childIt, x, y, visible);
        if (hit != UI_INVALID_HANDLE)
            return hit;
    }

    bool hit = gts::ui::detail::containsUiPoint(node.computedLayout.bounds, x, y);
    if (node.type == UiNodeType::Circle)
    {
        const auto rect = circleBounds(node, metrics);
        if (rect.width <= 0.0f || rect.height <= 0.0f)
            return UI_INVALID_HANDLE;
        const float dx = (x - rect.x) / rect.width - 0.5f;
        const float dy = (y - rect.y) / rect.height - 0.5f;
        hit = dx * dx + dy * dy <= 0.25f;
    }
    if (node.state.interactable && hit)
        return handle;

    return UI_INVALID_HANDLE;
}

UiComputedStyle UiDocument::resolveComputedStyle(const UiNode& node, const UiTheme* theme) const
{
    UiComputedStyle computed;
    if (theme != nullptr)
        theme->resolveNodeStyle(node.style, node.state, computed);
    return computed;
}

UiTextData UiDocument::resolveTextData(const UiNode& node, const UiTheme* theme) const
{
    UiTextData            data  = std::get<UiTextData>(node.payload);
    const UiComputedStyle style = resolveComputedStyle(node, theme);

    if (style.hasForegroundColor)
        data.color = style.foregroundColor;
    if (style.hasTypography)
    {
        if (!style.typography.fontAsset.empty())
            data.fontAsset = style.typography.fontAsset;
        data.scale = style.typography.scale;
        if (style.typography.fontSizePixels > 0.0f)
            data.fontSizePixels = style.typography.fontSizePixels;
        data.lineHeight    = style.typography.lineHeight;
        data.letterSpacing = style.typography.letterSpacing;
    }
    if (style.hasOpacity)
        data.color.a *= style.opacity;

    return data;
}

UiColor UiDocument::resolveFillColor(const UiNode& node, const UiTheme* theme, UiColor fallback) const
{
    const UiComputedStyle style = resolveComputedStyle(node, theme);
    UiColor               color = fallback;

    if (style.hasSkin && style.skin.type == UiPanelSkinType::SolidColor)
        color = style.skin.color;
    else if (style.hasBackgroundColor)
        color = style.backgroundColor;

    if (style.hasOpacity)
        color.a *= style.opacity;
    return color;
}

UiPanelSkin UiDocument::resolvePanelSkinForNode(const UiNode& node, const UiTheme* theme, UiPanelSkin fallback) const
{
    const UiComputedStyle style = resolveComputedStyle(node, theme);
    UiPanelSkin           skin  = style.hasSkin ? style.skin : fallback;
    if (style.hasPadding)
        skin.contentPadding = style.padding;
    if (style.hasOpacity)
    {
        skin.color.a *= style.opacity;
        skin.tint.a *= style.opacity;
    }
    return skin;
}

void UiDocument::rebuildVisualRecursive(UiHandle       handle,
                                        bool           parentVisible,
                                        const UiRect&  inheritedClip,
                                        const UiTheme* theme)
{
    const UiNode& node    = nodes[handle];
    const bool    visible = parentVisible && node.isVisible();
    if (!visible || node.state.suppressVisuals)
        return;

    const UiRect effectiveClip = (node.layout.clipMode == UiClipMode::ClipChildren)
                                     ? gts::ui::detail::intersectUiRects(inheritedClip, node.computedLayout.bounds)
                                     : inheritedClip;

    switch (node.type)
    {
    case UiNodeType::Container:
        break;

    case UiNodeType::Rect:
    {
        const auto& data = std::get<UiRectData>(node.payload);
        UiPanelSkin fallback;
        fallback.type          = UiPanelSkinType::SolidColor;
        fallback.color         = data.color;
        const UiPanelSkin skin = resolvePanelSkinForNode(node, theme, fallback);
        if (skin.type == UiPanelSkinType::Image && !skin.imageAsset.empty())
        {
            visualList.primitives.push_back(UiImagePrimitive{
                node.handle, node.computedLayout.bounds, effectiveClip, skin.imageAsset, 0, skin.tint, 1.0f, 0.0f});
        }
        else if (skin.type == UiPanelSkinType::NineSlice && !skin.imageAsset.empty())
        {
            visualList.primitives.push_back(UiNineSlicePrimitive{
                node.handle, node.computedLayout.bounds, effectiveClip, skin.imageAsset, skin.tint, skin.slice});
        }
        else
        {
            const UiRect          bounds = node.computedLayout.bounds;
            const UiComputedStyle style  = resolveComputedStyle(node, theme);
            const float           borderThickness =
                style.hasBorderWidth ? style.borderWidth : std::max(0.0f, data.borderThickness);
            const float  cornerRadius = style.hasBorderRadius ? style.borderRadius : std::max(0.0f, data.cornerRadius);
            UiColor      borderColor  = style.hasBorderColor ? style.borderColor : data.borderColor;
            UiColor      shadowColor  = style.hasShadowColor ? style.shadowColor : data.shadowColor;
            const UiVec2 unit         = data.usePixelMetrics ? metrics.unitsPerPixel() : UiVec2{1.0f, 1.0f};
            const UiVec2 offset       = style.hasShadowOffset ? style.shadowOffset : data.shadowOffset;
            const UiVec2 shadowOffset{offset.x * unit.x, offset.y * unit.y};
            const float  shadowBlur = style.hasShadowBlur ? style.shadowBlur : data.shadowBlur;
            if (style.hasOpacity)
            {
                borderColor.a *= style.opacity;
                shadowColor.a *= style.opacity;
            }
            const UiColor fillColor = resolveFillColor(node, theme, data.color);
            if (shadowColor.a > 0.0f && (std::fabs(shadowOffset.x) > 0.000001f ||
                                         std::fabs(shadowOffset.y) > 0.000001f || shadowBlur > 0.000001f))
            {
                if (shadowBlur <= 0.000001f)
                {
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle,
                        {bounds.x + shadowOffset.x, bounds.y + shadowOffset.y, bounds.width, bounds.height},
                        effectiveClip,
                        shadowColor,
                        cornerRadius,
                        data.usePixelMetrics});
                }
                else
                {
                    constexpr int ShadowLayers = 6;
                    for (int layer = ShadowLayers; layer >= 1; --layer)
                    {
                        const float t       = static_cast<float>(layer) / static_cast<float>(ShadowLayers);
                        const float spread  = shadowBlur * t;
                        const float spreadX = spread * unit.x;
                        const float spreadY = spread * unit.y;
                        const float weight =
                            static_cast<float>(ShadowLayers - layer + 1) / static_cast<float>(ShadowLayers);
                        UiColor layerColor = shadowColor;
                        layerColor.a *= weight * 0.28f;
                        visualList.primitives.push_back(UiRectPrimitive{node.handle,
                                                                        {bounds.x + shadowOffset.x - spreadX,
                                                                         bounds.y + shadowOffset.y - spreadY,
                                                                         bounds.width + spreadX * 2.0f,
                                                                         bounds.height + spreadY * 2.0f},
                                                                        effectiveClip,
                                                                        layerColor,
                                                                        cornerRadius + spread,
                                                                        data.usePixelMetrics});
                    }
                }
            }

            if (borderThickness > 0.0f && borderColor.a > 0.0f)
            {
                if (cornerRadius > 0.0f && fillColor.a > 0.0f)
                {
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle, bounds, effectiveClip, borderColor, cornerRadius, data.usePixelMetrics});

                    const float  insetX      = std::min(borderThickness * unit.x, bounds.width * 0.5f);
                    const float  insetY      = std::min(borderThickness * unit.y, bounds.height * 0.5f);
                    const UiRect innerBounds = {bounds.x + insetX,
                                                bounds.y + insetY,
                                                std::max(0.0f, bounds.width - insetX * 2.0f),
                                                std::max(0.0f, bounds.height - insetY * 2.0f)};
                    if (innerBounds.width > 0.0f && innerBounds.height > 0.0f)
                    {
                        visualList.primitives.push_back(UiRectPrimitive{node.handle,
                                                                        innerBounds,
                                                                        effectiveClip,
                                                                        fillColor,
                                                                        std::max(0.0f, cornerRadius - borderThickness),
                                                                        data.usePixelMetrics});
                    }
                }
                else
                {
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle, bounds, effectiveClip, fillColor, cornerRadius, data.usePixelMetrics});

                    const float thicknessX = std::min(borderThickness * unit.x, bounds.width);
                    const float thicknessY = std::min(borderThickness * unit.y, bounds.height);
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle, {bounds.x, bounds.y, bounds.width, thicknessY}, effectiveClip, borderColor});
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle,
                        {bounds.x, bounds.y + std::max(0.0f, bounds.height - thicknessY), bounds.width, thicknessY},
                        effectiveClip,
                        borderColor});
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle, {bounds.x, bounds.y, thicknessX, bounds.height}, effectiveClip, borderColor});
                    visualList.primitives.push_back(UiRectPrimitive{
                        node.handle,
                        {bounds.x + std::max(0.0f, bounds.width - thicknessX), bounds.y, thicknessX, bounds.height},
                        effectiveClip,
                        borderColor});
                }
            }
            else
            {
                visualList.primitives.push_back(
                    UiRectPrimitive{node.handle, bounds, effectiveClip, fillColor, cornerRadius, data.usePixelMetrics});
            }
        }
        break;
    }

    case UiNodeType::Image:
    {
        const auto& data = std::get<UiImageData>(node.payload);
        UiPanelSkin fallback;
        fallback.type          = UiPanelSkinType::Image;
        fallback.imageAsset    = data.imageAsset;
        fallback.tint          = data.tint;
        const UiPanelSkin skin = resolvePanelSkinForNode(node, theme, fallback);
        visualList.primitives.push_back(
            UiImagePrimitive{node.handle,
                             node.computedLayout.bounds,
                             effectiveClip,
                             skin.type == UiPanelSkinType::Image ? skin.imageAsset : data.imageAsset,
                             data.textureID,
                             skin.type == UiPanelSkinType::Image ? skin.tint : data.tint,
                             data.imageAspect,
                             data.rotation,
                             data.fitInside,
                             data.colorSpace});
        break;
    }

    case UiNodeType::NineSlice:
    {
        const auto& data = std::get<UiNineSliceData>(node.payload);
        UiPanelSkin fallback;
        fallback.type          = UiPanelSkinType::NineSlice;
        fallback.imageAsset    = data.imageAsset;
        fallback.tint          = data.tint;
        fallback.slice         = data.slice;
        const UiPanelSkin skin = resolvePanelSkinForNode(node, theme, fallback);
        visualList.primitives.push_back(
            UiNineSlicePrimitive{node.handle,
                                 node.computedLayout.bounds,
                                 effectiveClip,
                                 skin.type == UiPanelSkinType::NineSlice ? skin.imageAsset : data.imageAsset,
                                 skin.type == UiPanelSkinType::NineSlice ? skin.tint : data.tint,
                                 skin.type == UiPanelSkinType::NineSlice ? skin.slice : data.slice});
        break;
    }

    case UiNodeType::Text:
    {
        const UiTextData data  = resolveTextData(node, theme);
        const UiVec2     scale = textScale(data);
        visualList.primitives.push_back(UiTextPrimitive{node.handle,
                                                        node.computedLayout.bounds,
                                                        effectiveClip,
                                                        data.text,
                                                        data.fontAsset,
                                                        data.color,
                                                        scale.x,
                                                        data.wrapMode,
                                                        data.horizontalAlign,
                                                        data.verticalAlign,
                                                        data.maxLines,
                                                        data.lineHeight,
                                                        data.letterSpacing,
                                                        scale.y});
        break;
    }

    case UiNodeType::Grid:
    {
        const auto& data = std::get<UiGridData>(node.payload);
        if (data.columns <= 0 || data.rows <= 0)
            break;

        const float cellWidth  = node.computedLayout.bounds.width / static_cast<float>(data.columns);
        const float cellHeight = node.computedLayout.bounds.height / static_cast<float>(data.rows);
        const float inset      = std::max(0.0f, data.cellInset);

        for (int y = 0; y < data.rows; ++y)
        {
            for (int x = 0; x < data.columns; ++x)
            {
                const UiGridCellData* cell  = data.cellAt(x, y);
                const UiColor         color = (cell && cell->visible) ? cell->color : data.hiddenColor;

                visualList.primitives.push_back(UiRectPrimitive{node.handle,
                                                                {node.computedLayout.bounds.x + x * cellWidth + inset,
                                                                 node.computedLayout.bounds.y + y * cellHeight + inset,
                                                                 std::max(0.0f, cellWidth - inset * 2.0f),
                                                                 std::max(0.0f, cellHeight - inset * 2.0f)},
                                                                effectiveClip,
                                                                color});
            }
        }
        break;
    }

    case UiNodeType::Line:
    {
        const auto&   data    = std::get<UiLineData>(node.payload);
        const UiRect& content = node.computedLayout.contentRect;
        const UiVec2  start   = {content.x + data.start.x * content.width, content.y + data.start.y * content.height};
        const UiVec2  end     = {content.x + data.end.x * content.width, content.y + data.end.y * content.height};
        visualList.primitives.push_back(UiLinePrimitive{
            node.handle, start, end, effectiveClip, resolveFillColor(node, theme, data.color), data.thickness});
        break;
    }

    case UiNodeType::Circle:
    {
        const auto& data   = std::get<UiCircleData>(node.payload);
        const auto  style  = resolveComputedStyle(node, theme);
        auto        stroke = data.stroke;
        if (style.hasBorderColor)
            stroke.color = style.borderColor;
        if (style.hasBorderWidth)
            stroke.widthPixels = style.borderWidth;
        if (style.hasOpacity)
        {
            stroke.color.a *= style.opacity;
            stroke.trackColor.a *= style.opacity;
        }
        visualList.primitives.push_back(UiCirclePrimitive{node.handle,
                                                          circleBounds(node, metrics),
                                                          effectiveClip,
                                                          resolveFillColor(node, theme, data.color),
                                                          data.segments,
                                                          stroke});
        break;
    }
    }

    for (UiHandle child : node.children)
        rebuildVisualRecursive(child, visible, effectiveClip, theme);

    if (const auto* container = std::get_if<UiContainerData>(&node.payload); container && container->verticalScroll)
    {
        const auto&  scroll   = *container->verticalScroll;
        const UiRect viewport = node.computedLayout.contentRect;
        if (scroll.indicatorColor.a > 0.0f && scroll.contentHeight > viewport.height)
        {
            const float  ratio = viewport.height / scroll.contentHeight;
            const float  width = UiVerticalScroll::indicatorWidthPixels * metrics.unitsPerPixel().x;
            const UiRect thumb{viewport.x + viewport.width - width,
                               viewport.y - node.layout.contentOffset.y * ratio,
                               width,
                               viewport.height * ratio};
            visualList.primitives.push_back(UiRectPrimitive{handle,
                                                            thumb,
                                                            effectiveClip,
                                                            scroll.indicatorColor,
                                                            UiVerticalScroll::indicatorWidthPixels * 0.5f,
                                                            true});
        }
    }
}
