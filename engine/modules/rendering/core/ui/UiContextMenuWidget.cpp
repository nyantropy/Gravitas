#include "UiContextMenuWidget.h"

#include <algorithm>
#include <utility>
#include "UiIconWidget.h"
#include "UiModalManager.h"
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiContextMenuWidget::open(UiWidgetContext&                   context,
                                   UiVec2                             position,
                                   const std::string&                 title,
                                   std::span<const UiContextMenuItem> items,
                                   const UiContextMenuStyle&          style)
    {
        destroy(context);
        if (items.empty())
            return;

        palette                = style.row;
        const auto   host      = context.document.findNode(context.compositionRoot)->computedLayout.contentRect;
        const auto&  metrics   = context.document.surfaceMetrics();
        const float  rowHeight = std::max(34.f, style.fontSizePixels * 2.2f);
        const float  padding   = 6.f;
        const float  height    = rowHeight * (items.size() + !title.empty()) + 2 * padding +
                                 9.f * std::ranges::count(items, true, &UiContextMenuItem::separatorBefore);
        UiLayoutSpec layout;
        layout.fixedWidth  = std::min(host.width, 220.f / metrics.pixelWidth());
        layout.fixedHeight = std::min(host.height, height / metrics.pixelHeight());
        layout.offsetMin.x = std::clamp(position.x - host.x, 0.f, host.width - layout.fixedWidth);
        layout.offsetMin.y = std::clamp(position.y - host.y, 0.f, host.height - layout.fixedHeight);
        const float x      = padding / metrics.pixelWidth();
        const float y      = padding / metrics.pixelHeight();
        layout.padding     = {x, y, x, y};

        rootHandle = context.ui.createNode(context.surface, UiNodeType::Container, context.compositionRoot);
        context.ui.setLayout(context.surface, rootHandle, fillLayout());
        setWidgetState(context, rootHandle, true, true, true);
        const auto panel = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        context.ui.setLayout(context.surface, panel, layout);
        context.ui.setPayload(context.surface, panel, style.panel);
        setWidgetState(context, panel, true, true, true);
        UiSemanticDesc menu;
        menu.role       = UiSemanticRole::Menu;
        menu.name       = title;
        menu.ownerMount = context.mount;
        context.ui.setSemantics(context.surface, panel, menu);

        UiScrollViewDesc viewport;
        viewport.layout          = fillLayout();
        viewport.wheelStepPixels = rowHeight;
        viewport.indicatorColor  = palette.focusBorder;
        scroll.build(context, panel, viewport);
        UiStackWidget stack;
        UiStackDesc   list;
        list.layout = fillLayout();
        stack.build(context, scroll.root(), list);

        UiLayoutSpec row;
        row.constraints.minHeight = {UiLayoutUnit::Pixels, rowHeight};
        if (!title.empty())
        {
            UiLabelDesc caption;
            caption.layout              = row;
            caption.layout.padding.left = x;
            caption.font                = style.font;
            caption.fontSizePixels      = style.fontSizePixels;
            caption.styleClass.clear();
            caption.text          = title;
            caption.maxLines      = 1;
            caption.color         = palette.normal.text;
            caption.verticalAlign = UiVerticalAlign::Middle;
            UiLabelWidget heading;
            heading.build(context, stack.root(), caption);
        }
        UiModalDesc desc;
        desc.owner           = rootHandle;
        desc.dismissOnCancel = false;
        rows.reserve(items.size());
        for (const auto& item : items)
        {
            if (item.separatorBefore)
            {
                const auto   gap = context.ui.createNode(context.surface, UiNodeType::Container, stack.root());
                UiLayoutSpec spacer;
                spacer.constraints.minHeight = {UiLayoutUnit::Pixels, 9.f};
                context.ui.setLayout(context.surface, gap, spacer);
                const auto line                    = context.ui.createNode(context.surface, UiNodeType::Rect, gap);
                auto       rule                    = fillLayout();
                rule.constraints.preferredHeight   = {UiLayoutUnit::Pixels, 1.f};
                rule.constraints.verticalAlignment = UiLayoutAlignment::Center;
                context.ui.setLayout(context.surface, line, rule);
                context.ui.setPayload(context.surface, line, UiRectData{palette.normal.border});
                setWidgetState(context, line, true, false, false);
            }
            UiButtonDesc button;
            button.layout                  = row;
            button.text                    = item.label;
            button.enabled                 = item.enabled;
            button.font                    = style.font;
            button.fontSizePixels          = style.fontSizePixels;
            button.horizontalAlign         = UiHorizontalAlign::Left;
            button.labelLayout.offsetMin.x = (item.icon.empty() ? 10.f : 34.f) / metrics.pixelWidth();
            button.styleClass.clear();
            button.labelStyleClass.clear();
            button.semanticRole   = UiSemanticRole::MenuItem;
            button.wrapNavigation = true;
            auto& entry           = rows.emplace_back();
            entry.item            = item;
            entry.button.build(context, stack.root(), button);
            if (!item.icon.empty())
            {
                auto bounds                            = fillLayout();
                bounds.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 34.f};
                bounds.constraints.preferredHeight     = {UiLayoutUnit::Pixels, 17.f};
                bounds.constraints.horizontalAlignment = UiLayoutAlignment::Start;
                bounds.constraints.verticalAlignment   = UiLayoutAlignment::Center;
                UiIconWidget icon;
                icon.build(context, entry.button.root(), bounds);
                icon.sync(context,
                          item.icon,
                          item.enabled ? item.textColor.value_or(palette.normal.text) : palette.disabledText);
            }
            if (item.enabled && desc.initialFocus == UI_INVALID_HANDLE)
                desc.initialFocus = entry.button.root();
        }
        modal = context.ui.pushModal(context.surface, desc);
    }

    void UiContextMenuWidget::sync(UiWidgetContext& context)
    {
        for (auto& row : rows)
        {
            auto colors = palette;
            if (row.item.textColor)
                colors.normal.text = colors.highlightText = *row.item.textColor;
            row.button.sync(context, row.item.label, {true, row.item.enabled, false}, colors);
        }
    }

    void UiContextMenuWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (!valid() || event.consumed || event.phase != UiEventPhase::Target)
            return;
        if (event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::PointerClick && event.target == rootHandle))
        {
            destroy(context);
            event.consume();
            return;
        }
        scroll.onEvent(context, event);
        if (event.consumed)
            return;
        for (auto& row : rows)
        {
            if (event.target != row.button.root())
                continue;
            row.button.onEvent(context, event);
            if (row.button.consumePressed())
            {
                const auto id = row.item.id;
                destroy(context);
                action = id;
                event.consume();
            }
            return;
        }
    }

    std::optional<uint32_t> UiContextMenuWidget::consumeAction()
    {
        return std::exchange(action, std::nullopt);
    }

    void UiContextMenuWidget::destroy(UiWidgetContext& context)
    {
        action.reset();
        if (!valid())
            return;
        context.ui.popModal(context.surface, modal);
        modal = UI_INVALID_MODAL;
        rows.clear();
        UiWidget::destroy(context);
    }
} // namespace gts::ui
