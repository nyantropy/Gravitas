#include "UiTextFieldWidget.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <variant>

#include "GlyphLayoutEngine.h"
#include "GtsKey.h"
#include "InputBinding.h"
#include "ITextClipboard.h"
#include "UiAccessibilityManager.h"
#include "UiFocusManager.h"
#include "UiSurface.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiTextFieldWidget::build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc)
    {
        placeholder          = desc.text;
        if (desc.accessibilityName.empty())
            desc.accessibilityName = placeholder;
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

    void UiTextFieldWidget::sync(UiWidgetContext& context, std::string_view value)
    {
        active = context.ui.findSurface(context.surface)->focusManager().textInputFocusedNode() == rootHandle;
        if (!active)
            draft = value;
        const auto& caption = !active && draft.empty() ? placeholder : draft;
        const auto* label   = context.document.findNode(control.label());
        if (std::get<UiTextData>(label->payload).text != caption)
            control.setText(context, caption);

        // The placeholder and a user-entered value can have identical captions.
        auto*       accessibility = context.ui.accessibilityManager(context.surface);
        const auto* semantic      = accessibility->semanticDesc(rootHandle);
        if (semantic && semantic->value != draft)
            accessibility->applyBindingValue(context.document, rootHandle, UiBindableProperty::Text, draft);

        auto layout        = fillLayout();
        layout.anchorMin.x = 0.08f;
        setWidgetState(context, marker, active, false, false);
        if (!active)
        {
            context.ui.setLayout(context.surface, control.label(), layout);
            return;
        }

        const auto data = context.document.resolveTextData(*label, context.ui.theme(context.surface));
        if (font)
        {
            const auto scale = context.document.textScale(data);
            GlyphLayoutEngine::measureUiTextLine(*font, draft, scale.x, data.letterSpacing, &caretOffsets);
        }

        const float width  = context.document.findNode(rootHandle)->computedLayout.bounds.width;
        const float cursor = caret < caretOffsets.size() ? caretOffsets[caret] : 0.0f;
        const float offset = std::max(0.0f, cursor - width * 0.84f);
        layout.offsetMin.x = -offset;
        context.ui.setLayout(context.surface, control.label(), layout);

        const float start     = anchor < caretOffsets.size() ? caretOffsets[anchor] : 0.0f;
        auto        highlight = fillLayout();
        highlight.anchorMin   = {layout.anchorMin.x, 0.16f};
        highlight.anchorMax   = {layout.anchorMin.x, 0.84f};
        highlight.offsetMin.x = std::min(start, cursor) - offset;
        highlight.offsetMax.x = std::max(start, cursor) - offset;
        if (anchor == caret)
            highlight.constraints.minWidth = {UiLayoutUnit::Pixels, 1.5f};
        context.ui.setLayout(context.surface, marker, highlight);
        UiRectData rect;
        rect.color = data.color;
        if (anchor != caret)
            rect.color.a *= 0.28f;
        context.ui.setPayload(context.surface, marker, rect);
    }

    void UiTextFieldWidget::applyStyle(UiWidgetContext& context, const UiTextFieldStyle& style, bool invalid) const
    {
        const auto& state = context.document.findNode(rootHandle)->state;
        auto        face  = style.background;
        if (active)
            face.color = style.editingFill;
        else if (state.hovered)
            face.color = style.hoverFill;
        if (state.focused)
        {
            face.borderColor     = style.focusBorder;
            face.borderThickness = style.focusWidth;
        }
        if (invalid)
            face.borderColor = style.invalidBorder;
        context.ui.setPayload(context.surface, rootHandle, face);
    }

    void UiTextFieldWidget::beginEditing(UiWidgetContext& context)
    {
        if (!context.ui.findSurface(context.surface)
                 ->focusManager()
                 .requestTextInputFocus(context.document, rootHandle))
            return;

        original = draft;
        active   = true;
        anchor   = 0;
        caret    = draft.size();
    }

    void UiTextFieldWidget::onEvent(UiWidgetContext& context, UiEvent& event)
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
                const auto  right = std::ranges::lower_bound(caretOffsets, x);
                caret             = static_cast<size_t>(right - caretOffsets.begin());
                if (right != caretOffsets.begin() &&
                    (right == caretOffsets.end() || x - *std::prev(right) < *right - x))
                    --caret;
                // Key events may have shortened the draft since the last layout.
                caret  = std::min(caret, draft.size());
                anchor = caret;
            }
            else
                beginEditing(context);
            return;
        }
        if (!active || focus.textInputFocusedNode() != rootHandle)
            return;

        const size_t first = std::min(anchor, caret);
        const size_t last  = std::max(anchor, caret);
        if (event.type == UiEventType::TextInput)
        {
            event.consume();
            if (event.textCodepoint >= U' ' && event.textCodepoint <= U'~')
                replaceSelection(std::string(1, static_cast<char>(event.textCodepoint)));
            return;
        }

        if (event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::KeyDown && static_cast<GtsKey>(event.keyCode) == GtsKey::Escape))
        {
            if (draft != original)
            {
                draft   = original;
                changed = true;
            }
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
        // Some layouts report AltGr as Ctrl+Alt.
        if (!hasModifier(modifiers, ModifierFlags::Alt) &&
            (hasModifier(modifiers, ModifierFlags::Ctrl) || hasModifier(modifiers, ModifierFlags::Super)))
        {
            if (key == GtsKey::A)
            {
                anchor = 0;
                caret  = draft.size();
                return;
            }
            auto* clipboard = context.ui.textClipboard();
            if (key == GtsKey::C || key == GtsKey::X)
            {
                if (!clipboard || first == last || !clipboard->writeText(draft.substr(first, last - first)))
                    return;
                if (key == GtsKey::X)
                    replaceSelection({});
                return;
            }
            if (key == GtsKey::V)
            {
                if (clipboard)
                {
                    auto insertion = clipboard->readText();
                    if (!insertion.empty())
                        replaceSelection(std::move(insertion));
                }
                return;
            }
        }
        switch (key)
        {
        case GtsKey::Enter:
            if (submit())
                focus.clearTextInputFocus(context.document);
            return;
        case GtsKey::Home:
            caret = 0;
            break;
        case GtsKey::End:
            caret = draft.size();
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
            else if (caret < draft.size())
                ++caret;
            break;
        case GtsKey::Backspace:
        case GtsKey::Delete:
            if (anchor == caret)
            {
                if (key == GtsKey::Backspace && caret > 0)
                    --anchor;
                else if (key == GtsKey::Delete && caret < draft.size())
                    ++anchor;
            }
            if (anchor != caret)
                replaceSelection({});
            return;
        default:
            return;
        }
        if (!extend)
            anchor = caret;
    }

    void UiTextFieldWidget::replaceSelection(std::string insertion)
    {
        const size_t first = std::min(anchor, caret);
        const size_t count = std::max(anchor, caret) - first;
        if (!insertion.empty() && !prepareInsertion(insertion))
            return;

        draft.replace(first, count, insertion);
        changed = true;
        anchor = caret = first + insertion.size();
    }

    bool UiTextFieldWidget::prepareInsertion(std::string& insertion) const
    {
        // The current bitmap renderer advances one byte per glyph.
        return std::ranges::all_of(insertion,
                                   [](unsigned char ch)
                                   {
                                       return ch >= ' ' && ch <= '~';
                                   });
    }

    bool UiTextFieldWidget::submit()
    {
        return true;
    }

    const std::string& UiTextFieldWidget::text() const
    {
        return draft;
    }

    bool UiTextFieldWidget::consumeTextChanged()
    {
        return std::exchange(changed, false);
    }

    bool UiTextFieldWidget::editing() const
    {
        return active;
    }

    void UiTextFieldWidget::destroy(UiWidgetContext& context)
    {
        control.destroy(context);
        rootHandle = UI_INVALID_HANDLE;
        marker     = UI_INVALID_HANDLE;
        active     = false;
        changed    = false;
        draft.clear();
        original.clear();
        caretOffsets.clear();
    }
} // namespace gts::ui
