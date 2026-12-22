#include "UiColorSwatchWidget.h"

#include "UiNode.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiColorSwatchWidget::build(UiWidgetContext& context, UiHandle parent, const UiLayoutSpec& layout)
    {
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        context.ui.setLayout(context.surface, rootHandle, layout);
        setWidgetState(context, rootHandle, true, false, false);

        auto rectangle = [&](const UiLayoutSpec& bounds)
        {
            const auto handle = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
            context.ui.setLayout(context.surface, handle, bounds);
            setWidgetState(context, handle, true, false, false);
            return handle;
        };

        auto left        = fillLayout();
        left.anchorMax.x = 0.48f;
        opaque           = rectangle(left);

        // Keep the checkerboard behind a single translucent fill, even at zero alpha.
        constexpr int columns = 6;
        for (int row = 0; row < 2; ++row)
        {
            for (int column = 0; column < columns; ++column)
            {
                auto cell        = fillLayout();
                cell.anchorMin   = {0.5f + column * 0.5f / columns, row * 0.5f};
                cell.anchorMax   = {0.5f + (column + 1) * 0.5f / columns, (row + 1) * 0.5f};
                const float gray = (row + column) % 2 == 0 ? 0.18f : 0.58f;
                UiRectData  tile;
                tile.color = {gray, gray, gray, 1.0f};
                context.ui.setPayload(context.surface, rectangle(cell), tile);
            }
        }
        auto right        = fillLayout();
        right.anchorMin.x = 0.5f;
        tinted            = rectangle(right);
    }

    void UiColorSwatchWidget::sync(UiWidgetContext& context, UiColor color)
    {
        UiRectData fill;
        fill.color = color;
        context.ui.setPayload(context.surface, tinted, fill);
        fill.color.a         = 1.0f;
        fill.cornerRadius    = 4.0f;
        fill.usePixelMetrics = true;
        context.ui.setPayload(context.surface, opaque, fill);
    }
} // namespace gts::ui
