#include "ToolPaneWidgets.h"
#include <array>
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
    UiLayoutSpec toolStackItem(float height)
    {
        UiLayoutSpec layout;
        layout.constraints.preferredHeight = {UiLayoutUnit::Normalized, height};
        return layout;
    }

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

        if (style != ToolButtonStyle::Action)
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
        if (style == ToolButtonStyle::Row)
        {
            fill      = active ? ToolTheme::rowSelected : ToolTheme::rowBackground;
            textColor = active ? ToolTheme::focus : ToolTheme::mutedText;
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
            fill      = style == ToolButtonStyle::Row ? ToolTheme::rowHover : ToolTheme::buttonHover;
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

    std::string toolPageText(size_t offset, size_t visible, size_t total)
    {
        if (total == 0)
            return "0";
        return std::to_string(offset + 1) + "-" + std::to_string(offset + visible) + " / " + std::to_string(total);
    }

    void ToolSelectableRow::build(gts::ui::UiWidgetContext& context,
                                  UiHandle                  parent,
                                  BitmapFont*               font,
                                  const UiLayoutSpec&       layout,
                                  float                     fontSizePixels)
    {
        auto desc        = toolButton(font, "--", layout, fontSizePixels, UiHorizontalAlign::Left);
        desc.labelLayout = toolui::rect(0.03f, 0.0f, 0.94f, 1.0f);
        row.build(context, parent, desc);
    }

    void ToolSelectableRow::sync(gts::ui::UiWidgetContext& context, const ToolSelectableRowData& data)
    {
        std::string rowCaption;
        if (data.visible)
        {
            for (size_t i = 0; i < data.depth; ++i)
                rowCaption += "  ";
            if (data.hasChildren)
                rowCaption += data.expanded ? "v " : "> ";
            else
                rowCaption += "  ";
            if (!data.badge.empty())
                rowCaption += data.badge + " ";
            else if (!data.icon.empty())
                rowCaption += data.icon + " ";
            rowCaption += data.primary.empty() ? "--" : data.primary;
            if (!data.secondary.empty())
                rowCaption += "  " + data.secondary;
        }
        syncToolButton(
            context, row, data.visible, rowCaption, data.enabled, data.selected, ToolButtonStyle::Row, data.warning);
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

    UiHandle ToolSelectableRow::label() const
    {
        return row.label();
    }

    void ToolSelectableRow::destroy(gts::ui::UiWidgetContext& context)
    {
        row.destroy(context);
    }

    void
    ToolPager::build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const UiLayoutSpec& layout)
    {
        gts::ui::UiStackDesc desc;
        desc.layout = layout;
        desc.axis   = UiLayoutAxis::Horizontal;
        desc.gap    = DefaultEditorTheme.spacing.widgetGap;
        row.build(context, parent, desc);

        UiLayoutSpec buttonLayout;
        buttonLayout.constraints.grow = 1.0f;
        previous.build(context, row.root(), toolButton(font, "Prev", buttonLayout, ToolTheme::buttonTextScale));
        next.build(context, row.root(), toolButton(font, "Next", buttonLayout, ToolTheme::buttonTextScale));
    }

    void ToolPager::sync(gts::ui::UiWidgetContext& context, bool visible, bool hasPrevious, bool hasNext)
    {
        row.setVisible(context, visible);
        syncToolButton(context, previous, visible, "Prev", hasPrevious, false);
        syncToolButton(context, next, visible, "Next", hasNext, false);
    }

    void ToolPager::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
    {
        previous.onEvent(context, event);
        next.onEvent(context, event);
    }

    bool ToolPager::consumePreviousPressed()
    {
        return previous.consumePressed();
    }

    bool ToolPager::consumeNextPressed()
    {
        return next.consumePressed();
    }

    void ToolPager::destroy(gts::ui::UiWidgetContext& context)
    {
        previous.destroy(context);
        next.destroy(context);
        row.destroy(context);
    }
} // namespace gts::tools
