#include "UiSliderWidget.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "UiDragDropManager.h"
#include "UiSystem.h"

namespace gts::ui
{
    // Keep the thumb inside the hit area at both ends of the track.
    static constexpr float ThumbRadius = 0.02f;

    void UiSliderWidget::build(UiWidgetContext& context, UiHandle parent, const UiSliderDesc& desc)
    {
        style      = desc;
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Rect, parent);
        context.ui.setLayout(context.surface, rootHandle, desc.layout);
        setWidgetState(context, rootHandle, true, true, true);

        UiDragSourceDesc drag;
        drag.startThreshold = 0.0f;
        drag.allowDrop      = false;
        context.ui.registerDragSource(context.surface, rootHandle, drag);
        UiNavigationNodeDesc navigation;
        navigation.role             = UiNavigationRole::Slider;
        navigation.activateOnSubmit = false;
        context.ui.registerNavigationNode(context.surface, rootHandle, navigation);

        track = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        fill  = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        thumb = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        for (const UiHandle handle : {track, fill, thumb})
            setWidgetState(context, handle, true, false, false);

        auto layout      = fillLayout();
        layout.anchorMin = {ThumbRadius, 0.4f};
        layout.anchorMax = {1.0f - ThumbRadius, 0.6f};
        context.ui.setLayout(context.surface, track, layout);
        UiRectData rail;
        rail.usePixelMetrics = true;
        rail.cornerRadius    = 2.0f;
        rail.color           = desc.trackColor;
        context.ui.setPayload(context.surface, track, rail);
        rail.color = desc.fillColor;
        context.ui.setPayload(context.surface, fill, rail);
    }

    float UiSliderWidget::sync(UiWidgetContext& context, float value, float minValue, float maxValue, float increment)
    {
        minimum            = minValue;
        maximum            = std::max(minValue, maxValue);
        step               = increment;
        current            = std::clamp(value, minimum, maximum);
        const bool enabled = maximum > minimum && step > 0.0f;
        setWidgetState(context, rootHandle, true, enabled, enabled);
        if (!enabled || context.ui.dragDropManager(context.surface)->dragContext().source != rootHandle)
            draft.reset();

        const float displayed = draft.value_or(current);
        const float fraction  = enabled ? (displayed - minimum) / (maximum - minimum) : 0.0f;
        const float center    = std::lerp(ThumbRadius, 1.0f - ThumbRadius, fraction);
        auto        filled    = context.document.findNode(track)->layout;
        filled.anchorMax.x    = center;
        setWidgetState(context, fill, fraction > 0.0f, false, false);
        context.ui.setLayout(context.surface, fill, filled);

        auto layout      = fillLayout();
        layout.anchorMin = {center - ThumbRadius, 0.18f};
        layout.anchorMax = {center + ThumbRadius, 0.82f};
        context.ui.setLayout(context.surface, thumb, layout);
        const auto& state = context.document.findNode(rootHandle)->state;
        UiRectData  outline;
        outline.usePixelMetrics = true;
        outline.color           = {0, 0, 0, 0};
        outline.borderColor     = style.focusColor;
        outline.borderThickness = state.focused ? 1.0f : 0.0f;
        outline.cornerRadius    = 6.0f;
        context.ui.setPayload(context.surface, rootHandle, outline);

        UiRectData knob;
        knob.usePixelMetrics = true;
        knob.cornerRadius    = 8.0f;
        knob.color           = state.focused || state.hovered || draft ? style.focusColor : style.thumbColor;
        context.ui.setPayload(context.surface, thumb, knob);

        UiSemanticDesc semantic;
        semantic.role       = UiSemanticRole::Slider;
        semantic.name       = style.accessibilityName;
        semantic.ownerMount = context.mount;
        semantic.hasRange   = true;
        semantic.rangeMin   = minimum;
        semantic.rangeMax   = maximum;
        semantic.rangeValue = displayed;
        context.ui.setSemantics(context.surface, rootHandle, semantic);
        return displayed;
    }

    void UiSliderWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (!valid() || event.phase != UiEventPhase::Target || event.target != rootHandle)
            return;

        switch (event.type)
        {
        case UiEventType::DragStart:
        {
            const UiRect& bounds = context.document.findNode(thumb)->computedLayout.bounds;
            thumbPressX.reset();
            if (event.pointerX >= bounds.x && event.pointerX <= bounds.x + bounds.width)
                thumbPressX = event.pointerX;
            break;
        }
        case UiEventType::DragMove:
        {
            const UiRect& bounds = context.document.findNode(track)->computedLayout.bounds;
            if (bounds.width <= 0.0f)
                return;

            // A thumb grab preserves the pointer offset and any exact typed value.
            const float origin = thumbPressX ? current : minimum;
            const float delta  = (event.pointerX - thumbPressX.value_or(bounds.x)) / bounds.width;
            const float change = delta * (maximum - minimum);
            if (origin + change >= maximum)
                draft = maximum;
            else if (origin + change <= minimum)
                draft = minimum;
            else
                draft = std::clamp(origin + std::round(change / step) * step, minimum, maximum);
            break;
        }
        case UiEventType::DragCancel:
            draft.reset();
            break;
        case UiEventType::DragEnd:
            committed = std::exchange(draft, std::nullopt);
            break;
        case UiEventType::NavigationAdjust:
        {
            const float delta = event.navigationDirection == UiNavigationDirection::Left ? -step : step;
            committed         = std::clamp(current + delta, minimum, maximum);
            break;
        }
        default:
            return;
        }
        event.consume();
    }

    std::optional<float> UiSliderWidget::consumeCommittedValue()
    {
        return std::exchange(committed, std::nullopt);
    }

    void UiSliderWidget::destroy(UiWidgetContext& context)
    {
        UiWidget::destroy(context);
        track = fill = thumb = UI_INVALID_HANDLE;
        draft.reset();
        committed.reset();
    }
} // namespace gts::ui
