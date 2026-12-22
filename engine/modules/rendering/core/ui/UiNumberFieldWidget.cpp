#include "UiNumberFieldWidget.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>
#include <variant>

#include "GlyphLayoutEngine.h"
#include "GtsKey.h"
#include "InputBinding.h"
#include "UiFocusManager.h"
#include "UiSurface.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiNumberFieldWidget::build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc)
    {
        font                 = desc.font;
        desc.semanticRole    = UiSemanticRole::Textbox;
        desc.navigationRole  = UiNavigationRole::TextBox;
        desc.horizontalAlign = UiHorizontalAlign::Left;
        desc.wrapMode        = UiTextWrapMode::None;
        desc.layout.clipMode = UiClipMode::ClipChildren;
        desc.labelLayout     = fillLayout();
        control.build(context, parent, desc);
        rootHandle = control.root();
        marker     = context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle);
        setWidgetState(context, marker, false, false, false);
    }

    void UiNumberFieldWidget::sync(UiWidgetContext& context, float value, float minValue, float maxValue)
    {
        unsignedMode = false;
        minimum      = minValue;
        maximum      = maxValue;
        char       buffer[64];
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
        syncText(context, {buffer, static_cast<size_t>(result.ptr - buffer)});
    }

    void
    UiNumberFieldWidget::syncUnsigned(UiWidgetContext& context, uint32_t value, uint32_t minValue, uint32_t maxValue)
    {
        unsignedMode = true;
        minimumUInt  = minValue;
        maximumUInt  = maxValue;
        syncText(context, std::to_string(value));
    }

    void UiNumberFieldWidget::syncText(UiWidgetContext& context, std::string_view formatted)
    {
        active = context.ui.findSurface(context.surface)->focusManager().textInputFocusedNode() == rootHandle;
        if (!active)
            text = formatted;
        const auto* label = context.document.findNode(control.label());
        if (std::get<UiTextData>(label->payload).text != text)
            control.setText(context, text);

        const float width  = context.document.findNode(rootHandle)->computedLayout.bounds.width;
        const float cursor = active ? advance(context, caret) : 0.0f;
        const float offset = std::max(0.0f, cursor - width * 0.84f);
        auto        layout = fillLayout();
        layout.anchorMin.x = 0.08f;
        layout.offsetMin.x = -offset;
        context.ui.setLayout(context.surface, control.label(), layout);

        setWidgetState(context, marker, active, false, false);
        if (!active)
            return;

        const float start     = anchor == caret ? cursor : advance(context, anchor);
        auto        highlight = fillLayout();
        highlight.anchorMin   = {layout.anchorMin.x, 0.16f};
        highlight.anchorMax   = {layout.anchorMin.x, 0.84f};
        highlight.offsetMin.x = std::min(start, cursor) - offset;
        highlight.offsetMax.x = std::max(start, cursor) - offset;
        if (anchor == caret)
            highlight.constraints.minWidth = {UiLayoutUnit::Pixels, 1.5f};
        context.ui.setLayout(context.surface, marker, highlight);
        UiRectData rect;
        rect.color = context.document.resolveTextData(*label, context.ui.theme(context.surface)).color;
        if (anchor != caret)
            rect.color.a *= 0.28f;
        context.ui.setPayload(context.surface, marker, rect);
    }

    void UiNumberFieldWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (!valid() || event.phase != UiEventPhase::Target || event.target != rootHandle)
            return;

        control.onEvent(context, event);
        auto& focus = context.ui.findSurface(context.surface)->focusManager();
        if (control.consumePressed())
        {
            if (active && event.type == UiEventType::PointerClick)
            {
                const float x = event.pointerX - context.document.findNode(control.label())->computedLayout.bounds.x;
                caret         = 0;
                float left    = 0.0f;
                while (caret < text.size())
                {
                    const float right = advance(context, caret + 1);
                    if (x < (left + right) * 0.5f)
                        break;
                    left = right;
                    ++caret;
                }
                anchor = caret;
            }
            else if (focus.requestTextInputFocus(context.document, rootHandle))
            {
                active = true;
                anchor = 0;
                caret  = text.size();
            }
            return;
        }
        if (!active || focus.textInputFocusedNode() != rootHandle)
            return;

        const size_t first = std::min(anchor, caret);
        const size_t last  = std::max(anchor, caret);
        if (event.type == UiEventType::TextInput)
        {
            event.consume();
            const auto ch = event.textCodepoint;
            if ((ch < U'0' || ch > U'9') && ch != U'.' && ch != U',' && ch != U'-')
                return;
            text.replace(first, last - first, 1, ch == U',' ? '.' : static_cast<char>(ch));
            caret  = first + 1;
            anchor = caret;
            return;
        }

        if (event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::KeyDown && static_cast<GtsKey>(event.keyCode) == GtsKey::Escape))
        {
            focus.clearTextInputFocus(context.document);
            event.consume();
            return;
        }
        if (event.type != UiEventType::KeyDown)
            return;

        event.consume();
        const auto key       = static_cast<GtsKey>(event.keyCode);
        const auto modifiers = static_cast<ModifierFlags>(event.modifiers);
        const bool extend    = hasModifier(modifiers, ModifierFlags::Shift);
        switch (key)
        {
        case GtsKey::Enter:
            if (unsignedMode)
                committedUInt = parsedUnsigned();
            else
                committed = parsedValue();
            if (committed || committedUInt)
                focus.clearTextInputFocus(context.document);
            return;
        case GtsKey::A:
            if (hasModifier(modifiers, ModifierFlags::Ctrl) || hasModifier(modifiers, ModifierFlags::Super))
            {
                anchor = 0;
                caret  = text.size();
            }
            return;
        case GtsKey::Home:
            caret = 0;
            break;
        case GtsKey::End:
            caret = text.size();
            break;
        case GtsKey::ArrowLeft:
            if (!extend && first != last)
                caret = first;
            else if (caret > 0)
                --caret;
            break;
        case GtsKey::ArrowRight:
            if (!extend && first != last)
                caret = last;
            else if (caret < text.size())
                ++caret;
            break;
        case GtsKey::Backspace:
        case GtsKey::Delete:
            if (first != last)
            {
                text.erase(first, last - first);
                caret = first;
            }
            else if (key == GtsKey::Backspace && caret > 0)
                text.erase(--caret, 1);
            else if (key == GtsKey::Delete && caret < text.size())
                text.erase(caret, 1);
            anchor = caret;
            return;
        default:
            return;
        }
        if (!extend)
            anchor = caret;
    }

    float UiNumberFieldWidget::advance(const UiWidgetContext& context, size_t count) const
    {
        if (!font || count == 0)
            return 0.0f;
        const auto& node  = *context.document.findNode(control.label());
        const auto  data  = context.document.resolveTextData(node, context.ui.theme(context.surface));
        const auto  scale = context.document.textScale(data);
        return GlyphLayoutEngine::measureUiText(*font,
                                                text.substr(0, count),
                                                scale.x,
                                                0.0f,
                                                UiTextWrapMode::None,
                                                1,
                                                data.lineHeight,
                                                data.letterSpacing)
            .width;
    }

    std::optional<float> UiNumberFieldWidget::parsedValue() const
    {
        float      value  = 0;
        const auto end    = text.data() + text.size();
        const auto result = std::from_chars(text.data(), end, value, std::chars_format::fixed);
        if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value) || value < minimum ||
            value > maximum)
            return std::nullopt;
        return value;
    }

    std::optional<uint32_t> UiNumberFieldWidget::parsedUnsigned() const
    {
        uint32_t   value  = 0;
        const auto end    = text.data() + text.size();
        const auto result = std::from_chars(text.data(), end, value);
        if (result.ec != std::errc{} || result.ptr != end || value < minimumUInt || value > maximumUInt)
            return std::nullopt;
        return value;
    }

    bool UiNumberFieldWidget::editing() const
    {
        return active;
    }

    bool UiNumberFieldWidget::invalid() const
    {
        return active && (unsignedMode ? !parsedUnsigned() : !parsedValue());
    }

    std::optional<float> UiNumberFieldWidget::consumeCommittedValue()
    {
        return std::exchange(committed, std::nullopt);
    }

    std::optional<uint32_t> UiNumberFieldWidget::consumeCommittedUnsigned()
    {
        return std::exchange(committedUInt, std::nullopt);
    }

    void UiNumberFieldWidget::destroy(UiWidgetContext& context)
    {
        control.destroy(context);
        rootHandle = UI_INVALID_HANDLE;
        marker     = UI_INVALID_HANDLE;
        active     = false;
        committed.reset();
        committedUInt.reset();
    }
} // namespace gts::ui
