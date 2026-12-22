#include "ToolPaneWidgets.h"
#include <array>
#include <cstddef>
#include <string>
#include <vector>
#include "EngineToolUiHelpers.h"
#include "ToolTheme.h"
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
                        bool                      active)
    {
        widget.setVisible(context, visible);
        widget.setEnabled(context, visible && enabled);
        if (visible)
            widget.setText(context, text);
        const UiNode* node = context.ui.findNode(context.surface, widget.root());
        if (node == nullptr)
            return;

        UiColor fill      = active ? ToolTheme::buttonActive : ToolTheme::button;
        UiColor textColor = active ? ToolTheme::text : ToolTheme::mutedText;
        if (!node->state.enabled)
        {
            fill      = ToolTheme::disabled;
            textColor = ToolTheme::disabledText;
        }
        else if (node->state.pressed)
        {
            fill = ToolTheme::buttonPressed;
        }
        else if (node->state.hovered)
        {
            fill      = active ? ToolTheme::toggleHover : ToolTheme::buttonHover;
            textColor = ToolTheme::text;
        }

        toolui::setPanelPayload(context.ui,
                                context.surface,
                                widget.root(),
                                fill,
                                active ? ToolTheme::accent : ToolTheme::borderSubtle,
                                ToolTheme::panelBorderWidth,
                                {0.0f, 0.0f, 0.0f, 0.0f},
                                {},
                                ToolTheme::controlRadius);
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
        syncToolButton(context, row, data.visible, data.visible ? rowCaption : "--", data.enabled, data.selected);
        const UiNode* node = context.ui.findNode(context.surface, row.root());
        if (node == nullptr)
            return;

        UiColor fill = ToolTheme::rowBackground;
        UiColor text = data.selected ? ToolTheme::text : ToolTheme::mutedText;
        if (data.selected)
        {
            fill = ToolTheme::rowSelected;
        }
        else if (!data.enabled)
        {
            fill = ToolTheme::disabled;
            text = ToolTheme::disabledText;
        }
        else if (node->state.pressed)
        {
            fill = ToolTheme::buttonPressed;
        }
        else if (node->state.hovered)
        {
            fill = ToolTheme::rowHover;
            text = ToolTheme::text;
        }

        if (data.warning && data.enabled)
            text = ToolTheme::warning;

        toolui::setPanelPayload(context.ui,
                                context.surface,
                                row.root(),
                                fill,
                                data.selected ? ToolTheme::accent : ToolTheme::borderSubtle,
                                ToolTheme::panelBorderWidth,
                                {0.0f, 0.0f, 0.0f, 0.0f},
                                {},
                                ToolTheme::rowRadius);
        toolui::setTextColor(context.ui, context.surface, row.label(), text);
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
