#include "ToolPaneWidgets.h"
#include <algorithm>
#include <optional>
#include <span>
#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include "EngineToolUiHelpers.h"
#include "ToolTheme.h"
#include "UiAccessibilityManager.h"
#include "UiFocusManager.h"
#include "UiWidget.h"

namespace gts::tools
{
    gts::ui::UiLabelDesc toolLabel(BitmapFont*         font,
                                   const std::string&  text,
                                   const UiLayoutSpec& layout,
                                   UiColor             color,
                                   float               fontSizePixels,
                                   UiHorizontalAlign   align,
                                   int                 maxLines)
    {
        gts::ui::UiLabelDesc desc;
        desc.layout = layout;
        desc.text   = text;
        desc.font   = font;
        desc.styleClass.clear();
        desc.color           = color;
        desc.fontSizePixels  = fontSizePixels;
        desc.lineHeight      = 1.08f;
        desc.letterSpacing   = 0.0f;
        desc.horizontalAlign = align;
        desc.verticalAlign   = UiVerticalAlign::Middle;
        desc.wrapMode        = UiTextWrapMode::Word;
        desc.maxLines        = maxLines;
        return desc;
    }

    gts::ui::UiButtonDesc toolButton(BitmapFont*         font,
                                     const std::string&  text,
                                     const UiLayoutSpec& layout,
                                     float               fontSizePixels,
                                     UiHorizontalAlign   align)
    {
        gts::ui::UiButtonDesc desc;
        desc.layout = layout;
        desc.text   = text;
        desc.font   = font;
        desc.styleClass.clear();
        desc.labelStyleClass.clear();
        desc.textColor       = ToolTheme::text;
        desc.fontSizePixels  = fontSizePixels;
        desc.lineHeight      = 1.06f;
        desc.letterSpacing   = 0.0f;
        desc.horizontalAlign = align;
        desc.verticalAlign   = UiVerticalAlign::Middle;
        desc.wrapMode        = UiTextWrapMode::Word;
        desc.maxLines        = 2;
        return desc;
    }

    void styleToolField(gts::ui::UiWidgetContext& context, const gts::ui::UiTextFieldWidget& field, bool invalid)
    {
        const auto& state  = context.document.findNode(field.root())->state;
        const auto  fill   = field.editing() ? ToolTheme::inputActive
                             : state.hovered ? ToolTheme::inputHover
                                             : ToolTheme::inputBackground;
        const auto  border = invalid ? ToolTheme::error : state.focused ? ToolTheme::focus : ToolTheme::borderSubtle;
        toolui::setPanelPayload(context.ui,
                                context.surface,
                                field.root(),
                                fill,
                                border,
                                state.focused ? DefaultEditorTheme.borders.focusWidth : ToolTheme::panelBorderWidth,
                                {},
                                {},
                                ToolTheme::controlRadius);
    }

    void syncToolButton(gts::ui::UiWidgetContext& context,
                        gts::ui::UiButtonWidget&  widget,
                        bool                      visible,
                        const std::string&        text,
                        bool                      enabled,
                        bool                      active,
                        ToolButtonStyle           style,
                        bool                      warning)
    {
        widget.setVisible(context, visible);
        if (!visible)
            return;
        widget.setEnabled(context, enabled);

        const UiNode* label = context.document.findNode(widget.label());
        if (label && std::get<UiTextData>(label->payload).text != text)
            widget.setText(context, text);

        const UiNode* node = context.document.findNode(widget.root());
        if (!node)
            return;

        if (style == ToolButtonStyle::Row || style == ToolButtonStyle::Tab)
        {
            auto*       accessibility = context.ui.accessibilityManager(context.surface);
            const auto* semantic      = accessibility->semanticDesc(widget.root());
            if (semantic && semantic->selected != active)
            {
                auto updated     = *semantic;
                updated.selected = active;
                accessibility->setSemantic(widget.root(), std::move(updated));
            }
        }

        UiColor fill      = active ? ToolTheme::buttonActive : ToolTheme::button;
        UiColor border    = active ? ToolTheme::accent : ToolTheme::borderSubtle;
        UiColor textColor = active ? ToolTheme::text : ToolTheme::mutedText;
        float   radius    = ToolTheme::controlRadius;
        float   thickness = ToolTheme::panelBorderWidth;
        const bool row = style == ToolButtonStyle::Row || style == ToolButtonStyle::Section;
        if (row)
        {
            fill      = active ? ToolTheme::rowSelected : ToolTheme::rowBackground;
            textColor = active || style == ToolButtonStyle::Section ? ToolTheme::focus : ToolTheme::mutedText;
            radius    = ToolTheme::rowRadius;
            thickness = 0.0f;
        }
        else if (style == ToolButtonStyle::Tab)
        {
            fill      = active ? ToolTheme::viewportBar : ToolTheme::barBackground;
            radius    = 0.0f;
            thickness = 0.0f;
        }

        if (!enabled && !active)
        {
            fill      = ToolTheme::disabled;
            textColor = ToolTheme::disabledText;
        }
        else if (node->state.pressed)
            fill = ToolTheme::buttonPressed;
        else if (node->state.hovered && !active)
        {
            fill      = row ? ToolTheme::rowHover : ToolTheme::buttonHover;
            textColor = ToolTheme::text;
        }

        if (node->state.focused && context.ui.focusManager().navigationFocusedNode() == widget.root())
        {
            border    = ToolTheme::focus;
            thickness = DefaultEditorTheme.borders.focusWidth;
            textColor = ToolTheme::text;
            if (fill.a == 0.0f)
                fill = ToolTheme::paneBackground;
        }
        if (warning && enabled)
            textColor = ToolTheme::warning;

        toolui::setPanelPayload(
            context.ui, context.surface, widget.root(), fill, border, thickness, {0, 0, 0, 0}, {}, radius);
        toolui::setTextColor(context.ui, context.surface, widget.label(), textColor);
    }

    UiHandle dockRow(gts::ui::UiWidgetContext& context, UiHandle parent, UiDockEdge edge, float height)
    {
        const auto   row = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        UiLayoutSpec layout;
        layout.dock                        = edge;
        layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, height};
        context.ui.setLayout(context.surface, row, layout);
        gts::ui::setWidgetState(context, row, true, true, false);
        return row;
    }

    void ToolSearchField::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const std::string&        prompt)
    {
        row                                  = dockRow(context, parent, UiDockEdge::Top, 56);
        auto layout                          = gts::ui::fillLayout();
        layout.constraints.verticalAlignment = UiLayoutAlignment::Center;
        layout.constraints.preferredHeight   = {UiLayoutUnit::Pixels, ToolListSectionDesc{}.rowHeightPixels};
        auto desc                            = toolButton(font, prompt, layout, ToolTheme::bodyTextScale);
        desc.accessibilityName               = prompt;
        field.build(context, row, desc);
        layout.anchorMin.x = 0.78f;
        clear.build(context, row, toolButton(font, "Clear", layout, ToolTheme::buttonTextScale));
    }

    void ToolSearchField::sync(gts::ui::UiWidgetContext& context, const std::string& value, bool visible)
    {
        gts::ui::setWidgetState(context, row, visible, visible, false);
        if (!visible)
            return;
        auto layout        = context.document.findNode(field.root())->layout;
        layout.anchorMax.x = value.empty() ? 1.0f : 0.75f;
        context.ui.setLayout(context.surface, field.root(), layout);
        field.sync(context, value);
        styleToolField(context, field);
        syncToolButton(context, clear, !value.empty(), "Clear", true, false);
    }

    void ToolSearchField::onEvent(gts::ui::UiWidgetContext& context,
                                  UiEvent&                  event,
                                  ToolCommandQueue&         commands,
                                  ToolCommandType           type)
    {
        field.onEvent(context, event);
        if (field.consumeTextChanged())
        {
            ToolCommand command(type);
            command.value = field.text();
            commands.push(std::move(command));
            return;
        }
        clear.onEvent(context, event);
        if (clear.consumePressed())
            commands.push(type);
    }

    void ToolSearchField::destroy(gts::ui::UiWidgetContext& context)
    {
        clear.destroy(context);
        field.destroy(context);
    }

    void ToolSelectableRow::build(gts::ui::UiWidgetContext& context,
                                  UiHandle                  parent,
                                  BitmapFont*               font,
                                  const UiLayoutSpec&       layout,
                                  float                     fontSizePixels)
    {
        auto desc        = toolButton(font, "--", layout, fontSizePixels, UiHorizontalAlign::Left);
        desc.semanticRole = UiSemanticRole::ListItem;
        desc.labelLayout = toolui::rect(0.03f, 0.0f, 0.94f, 1.0f);
        if (layout.constraints.preferredHeight.unit == UiLayoutUnit::Content)
        {
            desc.labelLayout.constraints.preferredHeight   = {UiLayoutUnit::Content, 0.0f};
            desc.labelLayout.constraints.verticalAlignment = UiLayoutAlignment::Center;
            desc.maxLines                                  = 0;
        }
        row.build(context, parent, desc);
    }

    void ToolSelectableRow::sync(gts::ui::UiWidgetContext& context, const ToolSelectableRowData& data)
    {
        if (data.depth != depth)
        {
            depth              = data.depth;
            const float indent = 0.06f * static_cast<float>(std::min<size_t>(depth, 6));
            context.ui.setLayout(context.surface, row.label(), toolui::rect(0.03f + indent, 0, 0.94f - indent, 1));
        }
        std::string caption = data.primary.empty() ? data.id : data.primary;
        if (!data.secondary.empty())
            caption += "  " + data.secondary;
        syncToolButton(context, row, true, caption, true, data.selected, ToolButtonStyle::Row, data.warning);
    }

    void ToolSelectableRow::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        row.onEvent(context, event);
    }

    bool ToolSelectableRow::consumePressed()
    {
        return row.consumePressed();
    }

    UiHandle ToolSelectableRow::root() const
    {
        return row.root();
    }

    void ToolSelectableRow::destroy(gts::ui::UiWidgetContext& context)
    {
        row.destroy(context);
    }

    void ToolListSection::build(gts::ui::UiWidgetContext&  context,
                                UiHandle                   parent,
                                BitmapFont*                inFont,
                                const ToolListSectionDesc& desc)
    {
        font              = inFont;
        rowTextScale      = desc.rowTextScale;
        section           = context.ui.createNode(context.surface, UiNodeType::Container, parent);
        auto layout       = desc.stackLayout;
        layout.layoutMode = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, section, layout);
        gts::ui::setWidgetState(context, section, true, true, false);

        gts::ui::UiStackDesc heading;
        heading.layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, desc.headerHeightPixels};
        heading.layout.dock                        = UiDockEdge::Top;
        heading.axis                               = UiLayoutAxis::Horizontal;
        headerRow.build(context, section, heading);
        UiLayoutSpec labelLayout;
        labelLayout.constraints.grow = 1.0f;
        header.build(
            context, headerRow.root(), toolLabel(font, desc.title, labelLayout, ToolTheme::text, desc.headerScale));
        count.build(
            context,
            headerRow.root(),
            toolLabel(
                font, "0", labelLayout, ToolTheme::mutedText, ToolTheme::bodyTextScale, UiHorizontalAlign::Right));

        gts::ui::UiScrollViewDesc viewport;
        viewport.wheelStepPixels = desc.rowHeightPixels + DefaultEditorTheme.spacing.rowGapPixels;
        viewport.indicatorColor  = ToolTheme::mutedText;
        scroll.build(context, section, viewport);
        rowLayout.constraints.minHeight       = {UiLayoutUnit::Pixels, desc.rowHeightPixels};
        rowLayout.constraints.preferredHeight = {UiLayoutUnit::Content, 0.0f};

        gts::ui::UiStackDesc stack;
        stack.layout                = gts::ui::fillLayout();
        stack.layout.stackGapPixels = DefaultEditorTheme.spacing.rowGapPixels;
        rowStack.build(context, scroll.root(), stack);
    }

    void ToolListSection::sync(gts::ui::UiWidgetContext&                 context,
                               const std::vector<ToolSelectableRowData>& rowData,
                               const std::string&                        title,
                               std::optional<size_t>                     total)
    {
        if (!title.empty())
            header.setText(context, title);
        count.setText(context, std::to_string(total.value_or(rowData.size())));
        while (rows.size() < rowData.size())
            rows.emplace_back().build(context, rowStack.root(), font, rowLayout, rowTextScale);
        while (rows.size() > rowData.size())
        {
            rows.back().destroy(context);
            rows.pop_back();
        }

        UiHandle active = UI_INVALID_HANDLE;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            rows[i].sync(context, rowData[i]);
            if (rowData[i].selected)
                active = rows[i].root();
        }
        if (active != selected)
            scroll.reveal(context, active);
        selected = active;
    }

    void ToolListSection::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        scroll.onEvent(context, event);
        if (event.consumed || !gts::ui::eventTargetsHandle(event, section))
            return;
        for (ToolSelectableRow& row : rows)
            row.onEvent(context, event);
    }

    bool ToolListSection::consumeRowPressed(size_t& index)
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (rows[i].consumePressed())
            {
                index = i;
                return true;
            }
        }
        return false;
    }

    void ToolListSection::destroy(gts::ui::UiWidgetContext& context)
    {
        for (ToolSelectableRow& row : rows)
            row.destroy(context);
        rows.clear();
        header.destroy(context);
        count.destroy(context);
        headerRow.destroy(context);
        rowStack.destroy(context);
        scroll.destroy(context);
        context.ui.removeNode(context.surface, section);
        section  = UI_INVALID_HANDLE;
        selected = UI_INVALID_HANDLE;
    }
    void ToolToolbarRow::build(gts::ui::UiWidgetContext&              context,
                               UiHandle                               parent,
                               BitmapFont*                            font,
                               std::span<const ToolToolbarButtonSlot> slots,
                               float                                  fontSizePixels)
    {
        buttons.resize(slots.size());
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            buttons[i].build(
                context, parent, toolButton(font, slots[i].text, slots[i].layout, fontSizePixels, slots[i].align));
        }
    }

    void ToolToolbarRow::sync(gts::ui::UiWidgetContext& context,
                              size_t                    index,
                              bool                      visible,
                              const std::string&        text,
                              bool                      enabled,
                              bool                      active)
    {
        if (index >= buttons.size())
            return;
        syncToolButton(context, buttons[index], visible, text, enabled, active);
    }

    void ToolToolbarRow::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        for (gts::ui::UiButtonWidget& button : buttons)
            button.onEvent(context, event);
    }

    bool ToolToolbarRow::consumePressed(size_t index)
    {
        return index < buttons.size() && buttons[index].consumePressed();
    }

    void ToolToolbarRow::destroy(gts::ui::UiWidgetContext& context)
    {
        for (gts::ui::UiButtonWidget& button : buttons)
            button.destroy(context);
    }
} // namespace gts::tools
