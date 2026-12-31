#include "UiSplitterWidget.h"
#include "UiSystem.h"
#include "UiFocusManager.h"
#include "UiSurfaceMetrics.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace gts::ui
{
    void UiSplitterWidget::build(UiWidgetContext& context, UiHandle parent, const UiSplitterDesc& desc)
    {
        if (desc.edge == UiDockEdge::Fill)
            throw std::invalid_argument("A splitter needs a dock edge");
        style      = desc;
        vertical   = desc.edge == UiDockEdge::Bottom || desc.edge == UiDockEdge::Top;
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        rule       = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        setWidgetState(context, rule, true, false, false);
        UiDragSourceDesc drag;
        drag.allowDrop      = false;
        drag.startThreshold = 0;
        context.ui.registerDragSource(context.surface, rootHandle, drag);
        UiNavigationNodeDesc navigation;
        navigation.role               = UiNavigationRole::Slider;
        navigation.activateOnSubmit   = false;
        navigation.verticalAdjustment = vertical;
        context.ui.registerNavigationNode(context.surface, rootHandle, navigation);
    }

    void UiSplitterWidget::sync(UiWidgetContext&    context,
                                const UiLayoutSpec& layout,
                                bool                visible,
                                float               pixels,
                                float               minPixels,
                                float               maxPixels)
    {
        minimum            = minPixels;
        maximum            = std::max(minPixels, maxPixels);
        current            = std::clamp(pixels, minimum, maximum);
        const bool enabled = visible && maximum > minimum;
        setWidgetState(context, rootHandle, visible, enabled, enabled);
        if (!enabled)
        {
            dragging  = false;
            lastClick = {};
        }
        if (!visible)
            return;
        context.ui.setLayout(context.surface, rootHandle, layout);
        const auto& state = context.document.findNode(rootHandle)->state;
        const bool  highlighted =
            dragging || state.hovered ||
            (state.focused &&
             context.ui.findSurface(context.surface)->focusManager().navigationFocusedNode() == rootHandle);
        auto line = fillLayout();
        if (!highlighted)
        {
            const bool trailing  = style.edge == UiDockEdge::Left || style.edge == UiDockEdge::Top;
            auto&      thickness = vertical ? line.constraints.preferredHeight : line.constraints.preferredWidth;
            auto&      alignment = vertical ? line.constraints.verticalAlignment : line.constraints.horizontalAlignment;
            thickness            = {UiLayoutUnit::Pixels, 1};
            alignment            = trailing ? UiLayoutAlignment::End : UiLayoutAlignment::Start;
        }
        context.ui.setLayout(context.surface, rule, line);
        UiRectData bar;
        bar.color = highlighted ? style.focusColor : style.idleColor;
        context.ui.setPayload(context.surface, rule, bar);
        UiSemanticDesc semantic;
        semantic.role       = UiSemanticRole::Slider;
        semantic.name       = style.accessibilityName;
        semantic.ownerMount = context.mount;
        semantic.hasRange   = true;
        semantic.rangeMin   = minimum;
        semantic.rangeMax   = maximum;
        semantic.rangeValue = current;
        context.ui.setSemantics(context.surface, rootHandle, semantic);
    }

    void UiSplitterWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (event.phase != UiEventPhase::Target || event.target != rootHandle || !valid())
            return;
        const auto& metrics = context.document.surfaceMetrics();
        const float position =
            vertical ? event.pointerY * metrics.pixelHeight() : event.pointerX * metrics.pixelWidth();
        const float sign  = style.edge == UiDockEdge::Right || style.edge == UiDockEdge::Bottom ? -1.f : 1.f;
        float       value = current;
        switch (event.type)
        {
        case UiEventType::PointerDown:
        {
            const auto now = std::chrono::steady_clock::now();
            pointer        = position;
            if (now - lastClick < std::chrono::milliseconds(400))
            {
                lastClick = {};
                value     = style.defaultPixels;
            }
            else
                lastClick = now;
            start = std::clamp(value, minimum, maximum);
            break;
        }
        case UiEventType::DragStart:
            dragging = true;
            event.consume();
            return;
        case UiEventType::DragMove:
        case UiEventType::DragEnd:
            if (!dragging)
                return;
            if (std::abs(position - pointer) > 2)
                lastClick = {};
            value    = start + sign * (position - pointer);
            dragging = event.type == UiEventType::DragMove;
            break;
        case UiEventType::DragCancel:
            dragging = false;
            value    = start;
            break;
        case UiEventType::NavigationAdjust:
            value += sign * ((event.navigationDirection == UiNavigationDirection::Left ||
                              event.navigationDirection == UiNavigationDirection::Up)
                                 ? -8.f
                                 : 8.f);
            break;
        default:
            return;
        }
        value = std::clamp(std::round(value), minimum, maximum);
        if (value != current || event.type == UiEventType::DragEnd || event.type == UiEventType::DragCancel)
            change = UiSplitterChange{value, !dragging};
        event.consume();
    }

    std::optional<UiSplitterChange> UiSplitterWidget::consumeChange()
    {
        return std::exchange(change, std::nullopt);
    }
} // namespace gts::ui
