#include "UiDropdownWidget.h"

#include <algorithm>
#include <utility>
#include <variant>

#include "UiModalManager.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiDropdownWidget::build(UiWidgetContext& context, UiHandle parent, const UiDropdownDesc& desc)
    {
        style                          = desc;
        auto button                    = desc.button;
        button.labelLayout.anchorMax.x = 0.82f;
        trigger.build(context, parent, button);
        rootHandle = trigger.root();

        for (auto& line : chevron)
        {
            line = context.ui.createNode(context.surface, UiNodeType::Line, rootHandle);
            context.ui.setLayout(context.surface, line, fillLayout());
            setWidgetState(context, line, true, false, false);
        }
    }

    void UiDropdownWidget::sync(UiWidgetContext& context, const std::vector<UiDropdownOption>& choices, uint32_t value)
    {
        if (options != choices || selected != value)
        {
            close(context);
            options  = choices;
            selected = value;
        }

        const auto  choice = std::ranges::find(options, value, &UiDropdownOption::value);
        const auto& text   = choice == options.end() ? style.button.text : choice->label;
        if (std::get<UiTextData>(context.document.findNode(trigger.label())->payload).text != text)
            trigger.setText(context, text);

        const auto*  node   = context.document.findNode(rootHandle);
        const bool   open   = modal != UI_INVALID_MODAL;
        const UiRect anchor = node->computedLayout.bounds;
        UiLineData   edge;
        edge.color     = style.button.textColor.value_or(style.focus);
        edge.thickness = anchor.height * 0.06f;
        edge.end       = {0.895f, open ? 0.40f : 0.60f};
        for (size_t i = 0; i < chevron.size(); ++i)
        {
            edge.start = {i == 0 ? 0.865f : 0.925f, open ? 0.57f : 0.43f};
            context.ui.setPayload(context.surface, chevron[i], edge);
        }

        auto*       accessibility = context.ui.accessibilityManager(context.surface);
        const auto* semantic      = accessibility->semanticDesc(rootHandle);
        if (semantic && semantic->expanded != open)
        {
            auto updated                = *semantic;
            updated.expanded            = open;
            updated.relationships.popup = panel;
            accessibility->setSemantic(rootHandle, std::move(updated));
        }
        UiRectData face = style.background;
        if (open || node->state.focused)
        {
            face.borderColor     = style.focus;
            face.borderThickness = 1.5f;
        }
        if (node->state.hovered)
            face.color = style.hover;
        context.ui.setPayload(context.surface, rootHandle, face);
        if (!open)
            return;

        // The popup is a sibling of the scrollable pane, so the pane cannot clip it.
        const UiRect host    = context.document.findNode(context.compositionRoot)->computedLayout.contentRect;
        const float  gap     = anchor.height * 0.12f;
        const float  above   = anchor.y - host.y;
        const float  below   = host.height - above - anchor.height;
        const float  desired = anchor.height * static_cast<float>(rows.size()) + 2.0f * gap;
        const bool   flip    = below < desired + anchor.height * 0.5f && above > below;
        UiLayoutSpec layout;
        layout.fixedWidth  = anchor.width;
        layout.fixedHeight = std::min(desired, std::max(0.0f, (flip ? above : below) - gap));
        layout.offsetMin.x = anchor.x - host.x;
        layout.offsetMin.y = flip ? above - layout.fixedHeight - gap : above + anchor.height + gap;
        layout.padding     = {anchor.width * 0.025f, gap, anchor.width * 0.025f, gap};
        context.ui.setLayout(context.surface, panel, layout);

        UiLayoutSpec row;
        row.constraints.minHeight = {UiLayoutUnit::Normalized, anchor.height};
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto handle = rows[i].root();
            context.ui.setLayout(context.surface, handle, row);
            const auto& state    = context.document.findNode(handle)->state;
            UiRectData  fill     = style.background;
            fill.borderThickness = state.focused ? 1.5f : 0.0f;
            fill.borderColor     = style.focus;
            if (options[i].value == selected)
                fill.color = style.selected;
            else if (state.hovered)
                fill.color = style.hover;
            context.ui.setPayload(context.surface, handle, fill);
        }
    }

    void UiDropdownWidget::onEvent(UiWidgetContext& context, UiEvent& event)
    {
        if (event.consumed || event.phase != UiEventPhase::Target)
            return;
        if (modal == UI_INVALID_MODAL)
        {
            trigger.onEvent(context, event);
            if (!trigger.consumePressed() || options.empty())
                return;

            overlay = context.ui.createNode(context.surface, UiNodeType::Container, context.compositionRoot);
            context.ui.setLayout(context.surface, overlay, fillLayout());
            setWidgetState(context, overlay, true, true, true);
            panel = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
            context.ui.setPayload(context.surface, panel, style.background);
            setWidgetState(context, panel, true, true, true);
            UiSemanticDesc menu;
            menu.role       = UiSemanticRole::Menu;
            menu.name       = style.button.accessibilityName;
            menu.ownerMount = context.mount;
            context.ui.setSemantics(context.surface, panel, menu);

            UiScrollViewDesc viewport;
            viewport.layout          = fillLayout();
            viewport.wheelStepPixels = 32.0f;
            viewport.indicatorColor  = style.focus;
            scroll.build(context, panel, viewport);
            UiStackWidget stack;
            UiStackDesc   list;
            list.layout = fillLayout();
            stack.build(context, scroll.root(), list);

            UiButtonDesc option;
            option.font            = style.button.font;
            option.fontSizePixels  = style.button.fontSizePixels;
            option.textColor       = style.button.textColor;
            option.textScale       = style.button.textScale;
            option.labelLayout     = style.button.labelLayout;
            option.horizontalAlign = style.button.horizontalAlign;
            option.styleClass.clear();
            option.labelStyleClass = style.button.labelStyleClass;
            option.semanticRole    = UiSemanticRole::MenuItem;
            option.wrapNavigation  = true;
            UiHandle initial       = UI_INVALID_HANDLE;
            for (const auto& choice : options)
            {
                option.text = choice.label;
                auto& item  = rows.emplace_back();
                item.build(context, stack.root(), option);
                if (choice.value == selected)
                {
                    initial             = item.root();
                    auto* accessibility = context.ui.accessibilityManager(context.surface);
                    auto  semantic      = *accessibility->semanticDesc(initial);
                    semantic.selected   = true;
                    accessibility->setSemantic(initial, std::move(semantic));
                }
            }
            if (initial == UI_INVALID_HANDLE)
                initial = rows.front().root();
            scroll.reveal(context, initial);
            UiModalDesc desc;
            desc.owner           = overlay;
            desc.initialFocus    = initial;
            desc.dismissOnCancel = false;
            modal                = context.ui.pushModal(context.surface, desc);
            return;
        }

        if (!eventTargetsHandle(event, overlay))
            return;
        if (event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::PointerClick && event.target == overlay))
        {
            close(context);
            event.consume();
            return;
        }

        scroll.onEvent(context, event);
        if (event.consumed)
            return;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (event.target != rows[i].root())
                continue;
            rows[i].onEvent(context, event);
            if (rows[i].consumePressed())
            {
                if (options[i].value != selected)
                    committed = options[i].value;
                close(context);
            }
            return;
        }
    }

    void UiDropdownWidget::close(UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        context.ui.popModal(context.surface, modal);
        context.ui.removeNode(context.surface, overlay);
        modal   = UI_INVALID_MODAL;
        overlay = panel = UI_INVALID_HANDLE;
        rows.clear();
    }

    std::optional<uint32_t> UiDropdownWidget::consumeSelection()
    {
        return std::exchange(committed, std::nullopt);
    }

    void UiDropdownWidget::destroy(UiWidgetContext& context)
    {
        close(context);
        trigger.destroy(context);
        rootHandle = UI_INVALID_HANDLE;
        options.clear();
        committed.reset();
    }
} // namespace gts::ui
