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
    void UiTextFieldWidget::build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc, UiTextFieldMode mode)
    {
        multiline = mode == UiTextFieldMode::Multiline;
        if (multiline)
        {
            desc.verticalAlign = UiVerticalAlign::Top;
            desc.maxLines      = 0;
        }
        placeholder = desc.text;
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
    }

    void UiTextFieldWidget::layoutLines(const std::string& text, float width, float scale, float spacing)
    {
        if (!font || width <= 0 ||
            (!lines.empty() && text == measuredText && width == measuredWidth && scale == measuredScale &&
             spacing == measuredSpacing))
            return;
        measuredText    = text;
        measuredWidth   = width;
        measuredScale   = scale;
        measuredSpacing = spacing;
        std::vector<float> offsets;
        size_t             count = 0;
        size_t             begin = 0;
        do
        {
            GlyphLayoutEngine::measureUiTextLine(*font, std::string_view(text).substr(begin), scale, spacing, &offsets);
            const size_t length = offsets.size() - 1;
            size_t       start  = 0;
            do
            {
                size_t end  = start;
                size_t word = start;
                while (end < length && (end == start || offsets[end + 1] - offsets[start] <= width))
                {
                    if (text[begin + end] == ' ')
                        word = end + 1;
                    ++end;
                }
                if (end < length && word > start)
                    end = word;
                if (count == lines.size())
                    lines.emplace_back();
                auto& row = lines[count++];
                row.start = begin + start;
                row.offsets.resize(end - start + 1);
                for (size_t i = start; i <= end; ++i)
                    row.offsets[i - start] = offsets[i] - offsets[start];
                start = end;
            } while (start < length);
            begin += length + 1;
        } while (begin <= text.size());
        lines.resize(count);
    }

    size_t UiTextFieldWidget::caretLine() const
    {
        const auto next = std::ranges::upper_bound(lines, caret, {}, &Line::start);
        return next == lines.begin() ? 0 : static_cast<size_t>(next - lines.begin() - 1);
    }

    size_t UiTextFieldWidget::nearestCaret(size_t line, float x) const
    {
        const auto& row   = lines[line];
        const auto  right = std::ranges::lower_bound(row.offsets, x);
        auto        index = static_cast<size_t>(right - row.offsets.begin());
        if (right != row.offsets.begin() && (right == row.offsets.end() || x - *std::prev(right) < *right - x))
            --index;
        // Key events may have shortened the draft since the last layout.
        auto position = std::min(row.start + index, draft.size());
        if (line + 1 < lines.size() && position == lines[line + 1].start)
            --position;
        return position;
    }

    void UiTextFieldWidget::sync(UiWidgetContext& context, std::string_view value)
    {
        active = context.ui.findSurface(context.surface)->focusManager().textInputFocusedNode() == rootHandle;
        if (!active)
        {
            draft        = value;
            firstVisible = 0;
        }
        const auto* label = context.document.findNode(control.label());
        const auto& text  = !active && draft.empty() ? placeholder : draft;
        const auto  show  = [&](const std::string& caption)
        {
            if (std::get<UiTextData>(label->payload).text != caption)
                control.setText(context, caption);
            // The placeholder and a user-entered value can have identical captions.
            auto*       accessibility = context.ui.accessibilityManager(context.surface);
            const auto* semantic      = accessibility->semanticDesc(rootHandle);
            if (semantic && semantic->value != draft)
                accessibility->applyBindingValue(context.document, rootHandle, UiBindableProperty::Text, draft);
        };
        auto        layout = fillLayout();
        const float inset  = multiline ? .035f : .08f;
        layout.anchorMin.x = inset;
        if (!multiline && !active)
        {
            show(text);
            context.ui.setLayout(context.surface, control.label(), layout);
            for (const auto handle : markers)
                setWidgetState(context, handle, false, false, false);
            return;
        }
        const auto  data   = context.document.resolveTextData(*label, context.ui.theme(context.surface));
        const auto  bounds = context.document.findNode(rootHandle)->computedLayout.bounds;
        const auto  scale  = context.document.textScale(data);
        const float width  = bounds.width * (1 - 2 * inset);
        std::string visible;
        size_t      visibleCount = 1;
        if (multiline && font && width > 0 && scale.y > 0 && font->lineHeight > 0)
        {
            // Keep source offsets and whitespace intact. Soft breaks only appear in the rendered label.
            lineHeight = font->lineHeight * scale.y * std::max(.1f, data.lineHeight);
            layoutLines(text, width, scale.x, data.letterSpacing);
            const auto current = caretLine();
            visibleCount       = std::max<size_t>(1, static_cast<size_t>(bounds.height * .9f / lineHeight));
            if (active)
                firstVisible =
                    std::clamp(firstVisible, current + 1 > visibleCount ? current + 1 - visibleCount : 0, current);
            layout.anchorMin.y = .05f;
            for (size_t i = firstVisible; i < std::min(lines.size(), firstVisible + visibleCount); ++i)
            {
                if (i != firstVisible)
                    visible += '\n';
                visible.append(text, lines[i].start, lines[i].offsets.size() - 1);
            }
        }
        else
        {
            visible = text;
            if (active && font)
            {
                lines.resize(1);
                lines.front().start = 0;
                auto& offsets       = lines.front().offsets;
                GlyphLayoutEngine::measureUiTextLine(*font, draft, scale.x, data.letterSpacing, &offsets);
                if (caret < offsets.size())
                    layout.offsetMin.x = -std::max(0.f, offsets[caret] - width);
            }
        }
        show(visible);
        context.ui.setLayout(context.surface, control.label(), layout);

        size_t     used    = 0;
        const auto first   = std::min(anchor, caret);
        const auto last    = std::max(anchor, caret);
        const auto current = caretLine();
        for (size_t i = firstVisible; active && i < std::min(lines.size(), firstVisible + visibleCount); ++i)
        {
            const auto& row = lines[i];
            const auto  end = row.start + row.offsets.size() - 1;
            if (first == last ? i != current : first > end || last <= row.start)
                continue;
            if (used == markers.size())
                markers.push_back(context.ui.createNode(context.surface, UiNodeType::Rect, rootHandle));
            const auto marker = markers[used++];
            setWidgetState(context, marker, true, false, false);
            auto highlight        = fillLayout();
            highlight.anchorMin   = {inset, multiline ? .05f : .16f};
            highlight.anchorMax   = {inset, multiline ? .05f : .84f};
            highlight.offsetMin.x = layout.offsetMin.x + row.offsets[std::clamp(first, row.start, end) - row.start];
            highlight.offsetMax.x = layout.offsetMin.x + row.offsets[std::clamp(last, row.start, end) - row.start];
            if (multiline)
            {
                highlight.offsetMin.y = (i - firstVisible) * lineHeight;
                highlight.offsetMax.y = highlight.offsetMin.y + lineHeight;
            }
            highlight.constraints.minWidth = {UiLayoutUnit::Pixels, 1.5f};
            context.ui.setLayout(context.surface, marker, highlight);
            UiRectData rect;
            rect.color = data.color;
            if (anchor != caret)
                rect.color.a *= .28f;
            context.ui.setPayload(context.surface, marker, rect);
        }
        for (; used < markers.size(); ++used)
            setWidgetState(context, markers[used], false, false, false);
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
                const auto bounds = context.document.findNode(control.label())->computedLayout.bounds;
                if (!lines.empty())
                {
                    const float y = std::max(0.f, event.pointerY - bounds.y);
                    const auto  line =
                        multiline && lineHeight > 0 ? firstVisible + static_cast<size_t>(y / lineHeight) : 0;
                    caret  = nearestCaret(std::min(line, lines.size() - 1), event.pointerX - bounds.x);
                    anchor = caret;
                }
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
        if (multiline &&
            (key == GtsKey::ArrowUp || key == GtsKey::ArrowDown || key == GtsKey::Home || key == GtsKey::End))
            layoutLines(draft, measuredWidth, measuredScale, measuredSpacing);
        const auto line = caretLine();
        switch (key)
        {
        case GtsKey::Enter:
            if (multiline)
                replaceSelection("\n");
            else if (submit())
                focus.clearTextInputFocus(context.document);
            return;
        case GtsKey::ArrowUp:
        case GtsKey::ArrowDown:
        {
            if (!multiline || lines.empty())
                return;
            const auto& row = lines[line];
            const auto  x   = row.offsets[std::min(caret - row.start, row.offsets.size() - 1)];
            if (key == GtsKey::ArrowUp)
                caret = line == 0 ? 0 : nearestCaret(line - 1, x);
            else
                caret = line + 1 >= lines.size() ? draft.size() : nearestCaret(line + 1, x);
            break;
        }
        case GtsKey::Home:
            caret = multiline && !lines.empty() ? lines[line].start : 0;
            break;
        case GtsKey::End:
            caret = draft.size();
            if (multiline && line + 1 < lines.size())
                caret = std::min(caret, lines[line + 1].start - 1);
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
        if (multiline)
        {
            size_t written = 0;
            for (size_t i = 0; i < insertion.size(); ++i)
            {
                if (insertion[i] == '\r' && i + 1 < insertion.size() && insertion[i + 1] == '\n')
                    continue;
                insertion[written++] = insertion[i] == '\r' ? '\n' : insertion[i];
            }
            insertion.resize(written);
        }
        return std::ranges::all_of(insertion,
                                   [this](unsigned char ch)
                                   {
                                       return (ch >= ' ' && ch <= '~') || (multiline && ch == '\n');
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
        markers.clear();
        active  = false;
        changed = false;
        draft.clear();
        original.clear();
        lines.clear();
        firstVisible = 0;
    }
} // namespace gts::ui
