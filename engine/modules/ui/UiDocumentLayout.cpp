#include "UiDocument.h"

#include <cstddef>

#include <algorithm>
#include <cmath>
#include <vector>

#include "UiNodeQueries.h"
#include "UiGridGeometry.h"

namespace
{
    UiRect insetRect(const UiRect& rect, const UiThickness& inset)
    {
        const float left   = rect.x + inset.left;
        const float top    = rect.y + inset.top;
        const float right  = rect.x + rect.width - inset.right;
        const float bottom = rect.y + rect.height - inset.bottom;

        return {left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top)};
    }

    UiVec2 nonnegativeSize(float width, float height)
    {
        return {std::max(0.0f, width), std::max(0.0f, height)};
    }

    bool isExplicitLayoutLength(const UiLayoutLength& length)
    {
        return length.unit != UiLayoutUnit::Auto && length.unit != UiLayoutUnit::Content;
    }

    struct LayoutAxis
    {
        UiVec2 surface;
        float  parent;
        float  content;
        float  em;
        float  pixel;

        float resolve(const UiLayoutLength& length) const
        {
            switch (length.unit)
            {
            case UiLayoutUnit::Auto:
                return 0.0f;
            case UiLayoutUnit::Normalized:
                return length.value;
            case UiLayoutUnit::Percent:
            case UiLayoutUnit::ParentWidth:
            case UiLayoutUnit::ParentHeight:
                return parent * length.value;
            case UiLayoutUnit::SurfaceWidth:
                return surface.x * length.value;
            case UiLayoutUnit::SurfaceHeight:
                return surface.y * length.value;
            case UiLayoutUnit::Content:
                return content;
            case UiLayoutUnit::Em:
                return em * length.value;
            case UiLayoutUnit::Pixels:
                return pixel * length.value;
            }
            return 0.0f;
        }

        float constrain(float value, const UiLayoutLength& minimum, const UiLayoutLength& maximum) const
        {
            if (minimum.unit != UiLayoutUnit::Auto)
                value = std::max(value, resolve(minimum));
            if (maximum.unit != UiLayoutUnit::Auto)
                value = std::min(value, resolve(maximum));
            return std::max(0.0f, value);
        }
    };

    float stackGap(const UiLayoutSpec& layout, UiVec2 unitsPerPixel)
    {
        if (layout.stackGapPixels <= 0.0f)
            return layout.gap;
        const float unit = layout.stackAxis == UiLayoutAxis::Horizontal ? unitsPerPixel.x : unitsPerPixel.y;
        return layout.stackGapPixels * unit;
    }

    float layoutAlignmentOffset(UiLayoutAlignment alignment, float available, float size)
    {
        switch (alignment)
        {
        case UiLayoutAlignment::Start:
        case UiLayoutAlignment::Stretch:
            return 0.0f;

        case UiLayoutAlignment::Center:
            return (available - size) * 0.5f;

        case UiLayoutAlignment::End:
            return available - size;
        }

        return 0.0f;
    }

} // namespace

bool UiDocument::setPayload(UiHandle handle, const UiNodePayload& payload)
{
    UiNode* node = findNode(handle);
    if (!node)
        return false;
    if (node->payload == payload)
        return true;

    bool layout = std::holds_alternative<UiContainerData>(payload) || std::holds_alternative<UiImageData>(payload) ||
                  std::holds_alternative<UiGridData>(payload);
    if (const auto* text = std::get_if<UiTextData>(&payload))
    {
        // With both axes explicitly sized, text only changes layout through content limits or em sizing.
        const auto* previous = std::get_if<UiTextData>(&node->payload);
        const auto& limits   = node->layout.constraints;
        layout = !previous || previous->scale != text->scale || previous->fontSizePixels != text->fontSizePixels ||
                 !isExplicitLayoutLength(limits.preferredWidth) || !isExplicitLayoutLength(limits.preferredHeight) ||
                 limits.minWidth.unit == UiLayoutUnit::Content || limits.maxWidth.unit == UiLayoutUnit::Content ||
                 limits.minHeight.unit == UiLayoutUnit::Content || limits.maxHeight.unit == UiLayoutUnit::Content;
    }

    node->payload = payload;
    markDirty(handle, layout ? UiDirtyFlags::Layout | UiDirtyFlags::Visual : UiDirtyFlags::Visual);
    return true;
}

void UiDocument::setSurfaceMetrics(const UiSurfaceMetrics& value)
{
    const bool resized = metrics.pixelWidth() != value.pixelWidth() || metrics.pixelHeight() != value.pixelHeight();
    metrics            = value;
    if (resized)
        markDirty(rootHandle, UiDirtyFlags::Layout | UiDirtyFlags::Visual);
}

const UiSurfaceMetrics& UiDocument::surfaceMetrics() const
{
    return metrics;
}

UiVec2 UiDocument::textScale(const UiTextData& data) const
{
    const UiVec2 unitsPerPixel = metrics.unitsPerPixel();
    if (data.fontSizePixels > 0.0f)
        return {data.fontSizePixels * unitsPerPixel.x, data.fontSizePixels * unitsPerPixel.y};
    return {data.scale, data.scale};
}

void UiDocument::setViewportSize(float inViewportWidth, float inViewportHeight)
{
    if (viewportWidth == inViewportWidth && viewportHeight == inViewportHeight)
        return;

    viewportWidth  = inViewportWidth;
    viewportHeight = inViewportHeight;
    markDirty(rootHandle, UiDirtyFlags::Layout | UiDirtyFlags::Visual);
}

void UiDocument::updateLayout(float inViewportWidth, float inViewportHeight)
{
    updateLayout(inViewportWidth, inViewportHeight, UiTextMeasureCallback{}, nullptr);
}

void UiDocument::updateLayout(float                        inViewportWidth,
                              float                        inViewportHeight,
                              const UiTextMeasureCallback& textMeasure,
                              const UiTheme*               theme,
                              const UiTextMeasureCallback& measureWrapped)
{
    viewportWidth            = inViewportWidth;
    viewportHeight           = inViewportHeight;
    const UiVec2 surfaceSize = {viewportWidth, viewportHeight};

    UiNode& root                     = nodes[rootHandle];
    root.computedLayout.bounds       = {0.0f, 0.0f, viewportWidth, viewportHeight};
    root.computedLayout.contentRect  = root.computedLayout.bounds;
    root.computedLayout.clipRect     = root.computedLayout.bounds;
    root.computedLayout.measuredSize = surfaceSize;

    // Content height depends on the width assigned by the parent during arrangement.
    for (int pass = 0; pass < 2; ++pass)
    {
        const UiTextMeasureCallback unbounded;
        const auto&                 wrap = pass == 0 ? unbounded : measureWrapped;
        needsWrap                        = false;
        for (UiHandle child : root.children)
            measureLayoutRecursive(child, surfaceSize, surfaceSize, textMeasure, wrap, theme);

        needsWrap = needsWrap && measureWrapped;
        for (UiHandle child : root.children)
        {
            UiRect childRect = resolveCanvasChildRect(nodes[child], root.computedLayout.contentRect);
            arrangeLayoutRecursive(child, childRect, root.computedLayout.clipRect, surfaceSize);
        }
        if (!needsWrap)
            break;
    }

    dirtyFlags =
        static_cast<UiDirtyFlags>(static_cast<uint8_t>(dirtyFlags) & ~static_cast<uint8_t>(UiDirtyFlags::Layout));
}

UiVec2 UiDocument::measureLayoutRecursive(UiHandle                     handle,
                                          const UiVec2&                availableSize,
                                          const UiVec2&                surfaceSize,
                                          const UiTextMeasureCallback& textMeasure,
                                          const UiTextMeasureCallback& measureWrapped,
                                          const UiTheme*               theme)
{
    const UiVec2 unitsPerPixel = metrics.unitsPerPixel();
    UiNode& node        = nodes[handle];
    UiVec2  contentSize = {};

    if (node.type == UiNodeType::Text)
    {
        const UiTextData  textData = resolveTextData(node, theme);
        const auto        heightUnit = node.layout.constraints.preferredHeight.unit;
        const bool fitHeight = heightUnit == UiLayoutUnit::Content ||
                               (heightUnit == UiLayoutUnit::Auto && node.layout.heightMode == UiSizeMode::Fixed &&
                                node.layout.fixedHeight == 0.0f);
        const bool wrap      = fitHeight && textData.wrapMode == UiTextWrapMode::Word && textData.maxLines != 1;
        if (wrap && !measureWrapped)
            needsWrap = true;
        const auto&       measure = wrap && measureWrapped ? measureWrapped : textMeasure;
        UiTextMeasurement measurement;
        if (measure && measure(handle, textData, measurement))
            contentSize = nonnegativeSize(measurement.width, measurement.height);
        else
        {
            const UiVec2 scale      = textScale(textData);
            const float  width      = static_cast<float>(textData.text.size()) * scale.x * 0.55f;
            const float  lineHeight = scale.y * 1.25f * std::max(0.1f, textData.lineHeight);
            const float height =
                lineHeight * static_cast<float>(std::max(1, textData.maxLines == 0 ? 1 : textData.maxLines));
            contentSize = nonnegativeSize(width, height);
        }
    }
    else if (node.type == UiNodeType::Image)
    {
        if (const auto* image = std::get_if<UiImageData>(&node.payload))
            contentSize = nonnegativeSize(image->imageAspect, 1.0f);
    }
    else if (node.type == UiNodeType::Grid)
    {
        if (const auto* grid = std::get_if<UiGridData>(&node.payload))
            contentSize = nonnegativeSize(static_cast<float>(std::max(0, grid->columns)),
                                          static_cast<float>(std::max(0, grid->rows)));
    }

    std::vector<UiVec2> childSizes;
    childSizes.reserve(node.children.size());
    for (UiHandle child : node.children)
    {
        UiNode& childNode = nodes[child];
        if (!childNode.state.visible)
        {
            childNode.computedLayout.measuredSize = {};
            childSizes.push_back({});
            continue;
        }
        childSizes.push_back(
            measureLayoutRecursive(child, availableSize, surfaceSize, textMeasure, measureWrapped, theme));
    }

    UiVec2 childContentSize = {};
    if (!childSizes.empty())
    {
        switch (node.layout.layoutMode)
        {
        case UiLayoutMode::Stack:
        {
            const bool horizontal   = node.layout.stackAxis == UiLayoutAxis::Horizontal;
            float      main         = 0.0f;
            float      cross        = 0.0f;
            int        visibleCount = 0;
            for (std::size_t i = 0; i < childSizes.size(); ++i)
            {
                const UiNode& child = nodes[node.children[i]];
                if (!child.state.visible)
                    continue;
                ++visibleCount;
                main += horizontal ? childSizes[i].x : childSizes[i].y;
                cross = std::max(cross, horizontal ? childSizes[i].y : childSizes[i].x);
            }
            if (visibleCount > 1)
                main += stackGap(node.layout, unitsPerPixel) * static_cast<float>(visibleCount - 1);
            childContentSize = horizontal ? nonnegativeSize(main, cross) : nonnegativeSize(cross, main);
            break;
        }

        case UiLayoutMode::Grid:
        {
            const int columns    = std::max(1, node.layout.gridColumns);
            const int rows       = std::max(1, node.layout.gridRows);
            float     cellWidth  = 0.0f;
            float     cellHeight = 0.0f;
            for (UiVec2 size : childSizes)
            {
                cellWidth  = std::max(cellWidth, size.x);
                cellHeight = std::max(cellHeight, size.y);
            }
            childContentSize =
                nonnegativeSize(cellWidth * static_cast<float>(columns) +
                                    node.layout.gridColumnGap * static_cast<float>(std::max(0, columns - 1)),
                                cellHeight * static_cast<float>(rows) +
                                    node.layout.gridRowGap * static_cast<float>(std::max(0, rows - 1)));
            break;
        }

        case UiLayoutMode::Dock:
        case UiLayoutMode::Overlay:
        case UiLayoutMode::Aspect:
        case UiLayoutMode::Constraint:
        case UiLayoutMode::Scroll:
        case UiLayoutMode::Canvas:
        {
            for (UiVec2 size : childSizes)
            {
                childContentSize.x = std::max(childContentSize.x, size.x);
                childContentSize.y = std::max(childContentSize.y, size.y);
            }
            break;
        }
        }
    }

    if (auto* container = std::get_if<UiContainerData>(&node.payload); container && container->verticalScroll)
        container->verticalScroll->contentHeight = childContentSize.y;

    contentSize.x = std::max(contentSize.x, childContentSize.x + node.layout.padding.left + node.layout.padding.right);
    contentSize.y = std::max(contentSize.y, childContentSize.y + node.layout.padding.top + node.layout.padding.bottom);

    const auto*                text = std::get_if<UiTextData>(&node.payload);
    const UiVec2               em   = text ? textScale(*text) : UiVec2{0.02f, 0.02f};
    const LayoutAxis           horizontalAxis{surfaceSize, availableSize.x, contentSize.x, em.x, unitsPerPixel.x};
    const LayoutAxis           verticalAxis{surfaceSize, availableSize.y, contentSize.y, em.y, unitsPerPixel.y};
    const UiLayoutConstraints& constraints = node.layout.constraints;

    float width  = contentSize.x;
    float height = contentSize.y;
    if (isExplicitLayoutLength(constraints.preferredWidth))
    {
        width = horizontalAxis.resolve(constraints.preferredWidth);
    }
    else if (constraints.preferredWidth.unit == UiLayoutUnit::Content)
    {
        width = contentSize.x;
    }
    else if (node.layout.widthMode == UiSizeMode::Fixed && node.layout.fixedWidth > 0.0f)
    {
        width = node.layout.fixedWidth;
    }

    if (isExplicitLayoutLength(constraints.preferredHeight))
    {
        height = verticalAxis.resolve(constraints.preferredHeight);
    }
    else if (constraints.preferredHeight.unit == UiLayoutUnit::Content)
    {
        height = contentSize.y;
    }
    else if (node.layout.heightMode == UiSizeMode::Fixed && node.layout.fixedHeight > 0.0f)
    {
        height = node.layout.fixedHeight;
    }

    width  = horizontalAxis.constrain(width, constraints.minWidth, constraints.maxWidth);
    height = verticalAxis.constrain(height, constraints.minHeight, constraints.maxHeight);

    node.computedLayout.measuredSize = nonnegativeSize(width, height);
    return node.computedLayout.measuredSize;
}

void UiDocument::arrangeLayoutRecursive(UiHandle      handle,
                                        const UiRect& assignedRect,
                                        const UiRect& inheritedClip,
                                        const UiVec2& surfaceSize)
{
    const UiVec2 unitsPerPixel = metrics.unitsPerPixel();
    UiNode&    node      = nodes[handle];
    const bool forceClip = node.layout.layoutMode == UiLayoutMode::Scroll;

    const UiRect               innerSlot   = insetRect(assignedRect, node.layout.margin);
    const UiLayoutConstraints& constraints = node.layout.constraints;
    const auto*                text        = std::get_if<UiTextData>(&node.payload);
    const UiVec2               em          = text ? textScale(*text) : UiVec2{0.02f, 0.02f};
    const LayoutAxis           horizontalAxis{
        surfaceSize, innerSlot.width, node.computedLayout.measuredSize.x, em.x, unitsPerPixel.x};
    const LayoutAxis verticalAxis{
        surfaceSize, innerSlot.height, node.computedLayout.measuredSize.y, em.y, unitsPerPixel.y};

    float width  = innerSlot.width;
    float height = innerSlot.height;

    if (isExplicitLayoutLength(constraints.preferredWidth))
    {
        width = horizontalAxis.resolve(constraints.preferredWidth);
    }
    else if (constraints.preferredWidth.unit == UiLayoutUnit::Content)
    {
        width = node.computedLayout.measuredSize.x;
    }
    else if (constraints.horizontalAlignment != UiLayoutAlignment::Stretch)
    {
        width = std::min(width, node.computedLayout.measuredSize.x);
    }

    if (isExplicitLayoutLength(constraints.preferredHeight))
    {
        height = verticalAxis.resolve(constraints.preferredHeight);
    }
    else if (constraints.preferredHeight.unit == UiLayoutUnit::Content)
    {
        height = node.computedLayout.measuredSize.y;
    }
    else if (constraints.verticalAlignment != UiLayoutAlignment::Stretch)
    {
        height = std::min(height, node.computedLayout.measuredSize.y);
    }

    width  = horizontalAxis.constrain(width, constraints.minWidth, constraints.maxWidth);
    height = verticalAxis.constrain(height, constraints.minHeight, constraints.maxHeight);

    const float aspect = constraints.aspectRatio;
    if (aspect > 0.0f && width > 0.0f && height > 0.0f)
    {
        if (width / height > aspect)
            width = height * aspect;
        else
            height = width / aspect;
    }

    width  = std::min(width, innerSlot.width);
    height = std::min(height, innerSlot.height);

    const float x = innerSlot.x + layoutAlignmentOffset(constraints.horizontalAlignment, innerSlot.width, width);
    const float y = innerSlot.y + layoutAlignmentOffset(constraints.verticalAlignment, innerSlot.height, height);
    node.computedLayout.bounds = {x, y, std::max(0.0f, width), std::max(0.0f, height)};

    node.computedLayout.contentRect = insetRect(node.computedLayout.bounds, node.layout.padding);
    node.computedLayout.clipRect    = (node.layout.clipMode == UiClipMode::ClipChildren || forceClip)
                                          ? gts::ui::detail::intersectUiRects(inheritedClip, node.computedLayout.bounds)
                                          : inheritedClip;

    switch (node.layout.layoutMode)
    {
    case UiLayoutMode::Canvas:
        arrangeCanvasChildren(handle, surfaceSize, false);
        break;

    case UiLayoutMode::Scroll:
    {
        auto* container = std::get_if<UiContainerData>(&node.payload);
        // A provisional text pass only establishes widths. Commit scrolling at the final height.
        if (needsWrap || !container || !container->verticalScroll)
        {
            arrangeCanvasChildren(handle, surfaceSize, true);
            break;
        }

        auto&        scroll   = *container->verticalScroll;
        const UiRect viewport = node.computedLayout.contentRect;
        // Adding row heights and subtracting padding can round the same height differently.
        const float tolerance = 0.001f * unitsPerPixel.y;
        if (std::abs(scroll.contentHeight - viewport.height) <= tolerance)
            scroll.contentHeight = viewport.height;
        const float  minimum  = std::min(0.0f, viewport.height - scroll.contentHeight);
        float&       offset   = node.layout.contentOffset.y;
        offset                = std::clamp(offset + scroll.pendingPixels * unitsPerPixel.y, minimum, 0.0f);
        scroll.pendingPixels  = 0.0f;
        arrangeCanvasChildren(handle, surfaceSize, true);

        // The target may have just been mounted or resized. Use its newly arranged bounds.
        const UiHandle target = scroll.revealTarget;
        if (!isDescendantOf(target, handle))
            break;

        const UiRect row        = nodes.at(target).computedLayout.bounds;
        float        correction = 0.0f;
        if (row.y < viewport.y || row.height > viewport.height)
            correction = viewport.y - row.y;
        else if (row.y + row.height > viewport.y + viewport.height)
            correction = viewport.y + viewport.height - (row.y + row.height);
        if (std::abs(correction) > tolerance)
        {
            offset = std::clamp(offset + correction, minimum, 0.0f);
            arrangeCanvasChildren(handle, surfaceSize, true);
        }
        break;
    }

    case UiLayoutMode::Constraint:
    case UiLayoutMode::Overlay:
    case UiLayoutMode::Aspect:
    {
        for (UiHandle child : node.children)
            arrangeLayoutRecursive(child, node.computedLayout.contentRect, node.computedLayout.clipRect, surfaceSize);

        break;
    }

    case UiLayoutMode::Stack:
    {
        const bool   horizontal     = node.layout.stackAxis == UiLayoutAxis::Horizontal;
        const UiRect content        = node.computedLayout.contentRect;
        const float  availableMain  = horizontal ? content.width : content.height;
        const float  availableCross = horizontal ? content.height : content.width;

        float fixedMain    = 0.0f;
        float growTotal    = 0.0f;
        int   visibleCount = 0;
        for (UiHandle child : node.children)
        {
            const UiNode& childNode = nodes[child];
            if (!childNode.state.visible)
                continue;

            ++visibleCount;
            fixedMain += horizontal ? childNode.computedLayout.measuredSize.x + childNode.layout.margin.left +
                                          childNode.layout.margin.right
                                    : childNode.computedLayout.measuredSize.y + childNode.layout.margin.top +
                                          childNode.layout.margin.bottom;
            growTotal += std::max(0.0f, childNode.layout.constraints.grow);
        }

        const float gap       = stackGap(node.layout, unitsPerPixel);
        const float gapTotal  = visibleCount > 1 ? gap * static_cast<float>(visibleCount - 1) : 0.0f;
        const float extraMain = std::max(0.0f, availableMain - fixedMain - gapTotal);
        float       stackMain = fixedMain + gapTotal + (growTotal > 0.0f ? extraMain : 0.0f);
        float       cursor    = horizontal ? content.x : content.y;
        cursor += layoutAlignmentOffset(node.layout.mainAxisAlignment, availableMain, stackMain);

        for (UiHandle child : node.children)
        {
            UiNode& childNode = nodes[child];
            if (!childNode.state.visible)
                continue;

            UiVec2      size = childNode.computedLayout.measuredSize;
            const float grow = std::max(0.0f, childNode.layout.constraints.grow);
            if (growTotal > 0.0f && grow > 0.0f)
            {
                if (horizontal)
                    size.x += extraMain * (grow / growTotal);
                else
                    size.y += extraMain * (grow / growTotal);
            }

            if (node.layout.crossAxisAlignment == UiLayoutAlignment::Stretch)
            {
                if (horizontal)
                    size.y =
                        std::max(0.0f, availableCross - childNode.layout.margin.top - childNode.layout.margin.bottom);
                else
                    size.x =
                        std::max(0.0f, availableCross - childNode.layout.margin.left - childNode.layout.margin.right);
            }

            UiRect slot;
            if (horizontal)
            {
                slot = {cursor,
                        content.y,
                        size.x + childNode.layout.margin.left + childNode.layout.margin.right,
                        availableCross};
                cursor += slot.width + gap;
            }
            else
            {
                slot = {content.x,
                        cursor,
                        availableCross,
                        size.y + childNode.layout.margin.top + childNode.layout.margin.bottom};
                cursor += slot.height + gap;
            }

            arrangeLayoutRecursive(child, slot, node.computedLayout.clipRect, surfaceSize);
        }

        break;
    }

    case UiLayoutMode::Grid:
    {
        const int    columns        = std::max(1, node.layout.gridColumns);
        const int    rows           = std::max(1, node.layout.gridRows);
        const UiGridGeometry grid(node);

        for (UiHandle child : node.children)
        {
            UiNode&   childNode  = nodes[child];
            const int column     = std::clamp(childNode.layout.gridColumn, 0, columns - 1);
            const int row        = std::clamp(childNode.layout.gridRow, 0, rows - 1);
            const int columnSpan = std::clamp(childNode.layout.gridColumnSpan, 1, columns - column);
            const int rowSpan    = std::clamp(childNode.layout.gridRowSpan, 1, rows - row);

            arrangeLayoutRecursive(
                child, grid.slot(column, row, columnSpan, rowSpan), node.computedLayout.clipRect, surfaceSize);
        }

        break;
    }

    case UiLayoutMode::Dock:
    {
        UiRect remaining = node.computedLayout.contentRect;

        for (UiHandle child : node.children)
        {
            UiNode& childNode = nodes[child];
            if (!childNode.state.visible)
                continue;

            UiRect slot = remaining;
            switch (childNode.layout.dock)
            {
            case UiDockEdge::Left:
                slot.width = std::min(remaining.width, childNode.computedLayout.measuredSize.x);
                remaining.x += slot.width + node.layout.gap;
                remaining.width = std::max(0.0f, remaining.width - slot.width - node.layout.gap);
                break;

            case UiDockEdge::Right:
                slot.width      = std::min(remaining.width, childNode.computedLayout.measuredSize.x);
                slot.x          = remaining.x + remaining.width - slot.width;
                remaining.width = std::max(0.0f, remaining.width - slot.width - node.layout.gap);
                break;

            case UiDockEdge::Top:
                slot.height = std::min(remaining.height, childNode.computedLayout.measuredSize.y);
                remaining.y += slot.height + node.layout.gap;
                remaining.height = std::max(0.0f, remaining.height - slot.height - node.layout.gap);
                break;

            case UiDockEdge::Bottom:
                slot.height      = std::min(remaining.height, childNode.computedLayout.measuredSize.y);
                slot.y           = remaining.y + remaining.height - slot.height;
                remaining.height = std::max(0.0f, remaining.height - slot.height - node.layout.gap);
                break;

            case UiDockEdge::Fill:
                slot = remaining;
                break;
            }

            arrangeLayoutRecursive(child, slot, node.computedLayout.clipRect, surfaceSize);
        }

        break;
    }
    }
}

void UiDocument::arrangeCanvasChildren(UiHandle handle, const UiVec2& surfaceSize, bool forceClip)
{
    const UiVec2 unitsPerPixel = metrics.unitsPerPixel();
    UiNode& node       = nodes[handle];
    UiRect  parentRect = node.computedLayout.contentRect;
    if (auto* container = std::get_if<UiContainerData>(&node.payload); container && container->verticalScroll)
    {
        const auto& scroll = *container->verticalScroll;
        // Reserve the gutter before measuring wrapped rows so overflow cannot change their width.
        if (scroll.indicatorColor.a > 0.0f)
            parentRect.width =
                std::max(0.0f, parentRect.width - 2.0f * UiVerticalScroll::indicatorWidthPixels * unitsPerPixel.x);
        parentRect.height = std::max(parentRect.height, scroll.contentHeight);
    }
    parentRect.x += node.layout.contentOffset.x;
    parentRect.y += node.layout.contentOffset.y;

    const UiRect childClip =
        forceClip ? gts::ui::detail::intersectUiRects(node.computedLayout.clipRect, node.computedLayout.bounds)
                  : node.computedLayout.clipRect;
    for (UiHandle child : node.children)
    {
        UiRect childRect = resolveCanvasChildRect(nodes[child], parentRect);
        arrangeLayoutRecursive(child, childRect, childClip, surfaceSize);
    }
}

UiRect UiDocument::resolveCanvasChildRect(const UiNode& child, const UiRect& parentRect) const
{
    float x      = parentRect.x;
    float y      = parentRect.y;
    float width  = child.layout.fixedWidth;
    float height = child.layout.fixedHeight;

    if (child.layout.positionMode == UiPositionMode::Anchored)
    {
        const float left = parentRect.x + parentRect.width * child.layout.anchorMin.x + child.layout.offsetMin.x;
        const float top  = parentRect.y + parentRect.height * child.layout.anchorMin.y + child.layout.offsetMin.y;
        x                = left;
        y                = top;

        if (child.layout.widthMode == UiSizeMode::FromAnchors)
        {
            const float right = parentRect.x + parentRect.width * child.layout.anchorMax.x + child.layout.offsetMax.x;
            width             = std::max(0.0f, right - left);
        }

        if (child.layout.heightMode == UiSizeMode::FromAnchors)
        {
            const float bottom = parentRect.y + parentRect.height * child.layout.anchorMax.y + child.layout.offsetMax.y;
            height             = std::max(0.0f, bottom - top);
        }
    }
    else
    {
        x = parentRect.x + child.layout.offsetMin.x;
        y = parentRect.y + child.layout.offsetMin.y;
    }

    // Arrangement resolves explicit lengths against the slot. Using the measured
    // length as that slot would apply parent-relative constraints twice.
    if (width <= 0.0f)
        width = isExplicitLayoutLength(child.layout.constraints.preferredWidth) ? parentRect.width
                                                                                : child.computedLayout.measuredSize.x;
    if (height <= 0.0f)
        height = isExplicitLayoutLength(child.layout.constraints.preferredHeight) ? parentRect.height
                                                                                  : child.computedLayout.measuredSize.y;

    return {x, y, width, height};
}
