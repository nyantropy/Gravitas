#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "EngineToolUiHelpers.h"
#include "ToolTheme.h"
#include "UiWidget.h"

namespace gts::tools
{
    UiLayoutSpec toolStackItem(float height);

    gts::ui::UiLabelDesc toolLabel(BitmapFont*         font,
                                   const std::string&  text,
                                   const UiLayoutSpec& layout,
                                   UiColor             color,
                                   float               fontSizePixels,
                                   UiHorizontalAlign   align    = UiHorizontalAlign::Left,
                                   int                 maxLines = 2);

    gts::ui::UiButtonDesc toolButton(BitmapFont*         font,
                                     const std::string&  text,
                                     const UiLayoutSpec& layout,
                                     float               fontSizePixels,
                                     UiHorizontalAlign   align = UiHorizontalAlign::Center);

    enum class ToolButtonStyle
    {
        Action,
        Row,
        Tab
    };

    void syncToolButton(gts::ui::UiWidgetContext& context,
                        gts::ui::UiButtonWidget&  widget,
                        bool                      visible,
                        const std::string&        text,
                        bool                      enabled,
                        bool                      active,
                        ToolButtonStyle           style   = ToolButtonStyle::Action,
                        bool                      warning = false);

    std::string toolPageText(size_t offset, size_t visible, size_t total);

    struct ToolSelectableRowData
    {
        std::string icon;
        std::string badge;
        std::string primary;
        std::string secondary;
        size_t      depth       = 0;
        bool        visible     = true;
        bool        selected    = false;
        bool        enabled     = true;
        bool        warning     = false;
        bool        hasChildren = false;
        bool        expanded    = false;
    };

    class ToolSelectableRow
    {
        public:
        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout,
                   float                     fontSizePixels = ToolTheme::smallTextScale);

        void sync(gts::ui::UiWidgetContext& context, const ToolSelectableRowData& data);

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event);

        bool consumePressed();

        UiHandle root() const;

        void destroy(gts::ui::UiWidgetContext& context);

        private:
        gts::ui::UiButtonWidget row;
    };

    class ToolPager
    {
        public:
        void build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const UiLayoutSpec& layout);

        void sync(gts::ui::UiWidgetContext& context, bool visible, bool hasPrevious, bool hasNext);

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event);

        bool consumePreviousPressed();

        bool consumeNextPressed();

        void destroy(gts::ui::UiWidgetContext& context);

        private:
        gts::ui::UiStackWidget  row;
        gts::ui::UiButtonWidget previous;
        gts::ui::UiButtonWidget next;
    };

    struct ToolListSectionDesc
    {
        std::string  title;
        UiLayoutSpec   stackLayout  = toolui::rect(0.050f, 0.0f, 0.900f, 1.0f);
        UiLayoutLength headerHeight = {UiLayoutUnit::Pixels, 52.0f};
        UiLayoutLength rowHeight    = {UiLayoutUnit::Pixels, 34.0f};
        float          headerScale  = ToolTheme::headerTextScale;
        float          rowTextScale = ToolTheme::bodyTextScale;
        bool           showCount    = false;
        bool           showPager    = false;
        float          wheelStepPixels = 0.0f;
    };

    class ToolListSection
    {
        public:
        void
        build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const ToolListSectionDesc& desc);
        void sync(gts::ui::UiWidgetContext&                 context,
                  bool                                      visible,
                  const std::vector<ToolSelectableRowData>& rowData,
                  const std::string&                        countText   = {},
                  bool                                      hasPrevious = false,
                  bool                                      hasNext     = false);
        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event);
        bool consumePreviousPressed();
        bool consumeNextPressed();
        bool consumeRowPressed(size_t& index);
        void destroy(gts::ui::UiWidgetContext& context);

        private:
        UiHandle                       section  = UI_INVALID_HANDLE;
        UiHandle                       selected = UI_INVALID_HANDLE;
        BitmapFont*                    font     = nullptr;
        UiLayoutSpec                   rowLayout;
        float                          rowTextScale = 0.0f;
        gts::ui::UiLabelWidget         header;
        gts::ui::UiLabelWidget         count;
        gts::ui::UiStackWidget         headerRow;
        gts::ui::UiStackWidget         rowStack;
        gts::ui::UiScrollViewWidget    scroll;
        std::vector<ToolSelectableRow> rows;
        ToolPager                      pager;
        bool                           showPager = false;
    };

    struct ToolInspectorSectionDesc
    {
        std::string  title;
        UiLayoutSpec headerLayout = gts::ui::fillLayout();
        UiLayoutSpec stackLayout  = gts::ui::fillLayout();
        float        lineHeight   = ToolTheme::rowHeight;
        float        lineGap      = DefaultEditorTheme.spacing.widgetGap;
        float        titleScale   = ToolTheme::headerTextScale;
        float        lineScale    = ToolTheme::smallTextScale;
        UiColor      lineColor    = ToolTheme::mutedText;
        int          lineMaxLines = 2;
    };

    template <size_t LineCount> class ToolInspectorSection
    {
        public:
        void build(gts::ui::UiWidgetContext&       context,
                   UiHandle                        parent,
                   BitmapFont*                     font,
                   const ToolInspectorSectionDesc& desc)
        {
            gts::ui::UiPanelDesc headerDesc;
            headerDesc.layout = desc.headerLayout;
            headerDesc.styleClass.clear();
            headerDesc.enabled      = true;
            headerDesc.interactable = false;
            headerPanel.build(context, parent, headerDesc);
            toolui::setSurfacePayload(
                context.ui, context.surface, headerPanel.root(), toolui::SurfaceRole::SectionHeader);

            header.build(
                context, parent, toolLabel(font, desc.title, desc.headerLayout, ToolTheme::text, desc.titleScale));

            gts::ui::UiStackDesc stackDesc;
            stackDesc.layout = desc.stackLayout;
            stackDesc.axis   = UiLayoutAxis::Vertical;
            stackDesc.gap    = desc.lineGap;
            lineStack.build(context, parent, stackDesc);
            for (gts::ui::UiLabelWidget& line : lines)
            {
                line.build(context,
                           lineStack.root(),
                           toolLabel(font,
                                     "",
                                     toolStackItem(desc.lineHeight),
                                     desc.lineColor,
                                     desc.lineScale,
                                     UiHorizontalAlign::Left,
                                     desc.lineMaxLines));
            }
        }

        void sync(gts::ui::UiWidgetContext&       context,
                  bool                            visible,
                  const std::string&              title,
                  const std::vector<std::string>& textLines)
        {
            header.setVisible(context, visible);
            headerPanel.setVisible(context, visible);
            lineStack.setVisible(context, visible);
            if (visible)
                header.setText(context, title);

            for (size_t i = 0; i < lines.size(); ++i)
            {
                const bool lineVisible = visible && i < textLines.size();
                lines[i].setVisible(context, lineVisible);
                if (lineVisible)
                    lines[i].setText(context, textLines[i]);
            }
        }

        void destroy(gts::ui::UiWidgetContext& context)
        {
            header.destroy(context);
            headerPanel.destroy(context);
            for (gts::ui::UiLabelWidget& line : lines)
                line.destroy(context);
            lineStack.destroy(context);
        }

        private:
        gts::ui::UiPanelWidget                        headerPanel;
        gts::ui::UiLabelWidget                        header;
        gts::ui::UiStackWidget                        lineStack;
        std::array<gts::ui::UiLabelWidget, LineCount> lines;
    };

    struct ToolToolbarButtonSlot
    {
        std::string       text;
        UiLayoutSpec      layout = gts::ui::fillLayout();
        UiHorizontalAlign align  = UiHorizontalAlign::Center;
    };

    template <size_t ButtonCount> class ToolToolbarRow
    {
        public:
        void build(gts::ui::UiWidgetContext&                             context,
                   UiHandle                                              parent,
                   BitmapFont*                                           font,
                   const std::array<ToolToolbarButtonSlot, ButtonCount>& slots,
                   float                                                 fontSizePixels = ToolTheme::buttonTextScale)
        {
            for (size_t i = 0; i < buttons.size(); ++i)
            {
                buttons[i].build(
                    context, parent, toolButton(font, slots[i].text, slots[i].layout, fontSizePixels, slots[i].align));
            }
        }

        void sync(gts::ui::UiWidgetContext& context,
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

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event)
        {
            for (gts::ui::UiButtonWidget& button : buttons)
                button.onEvent(context, event);
        }

        bool consumePressed(size_t index)
        {
            return index < buttons.size() && buttons[index].consumePressed();
        }

        void destroy(gts::ui::UiWidgetContext& context)
        {
            for (gts::ui::UiButtonWidget& button : buttons)
                button.destroy(context);
        }

        private:
        std::array<gts::ui::UiButtonWidget, ButtonCount> buttons;
    };
} // namespace gts::tools
