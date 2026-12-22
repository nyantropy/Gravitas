#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "EngineToolUiHelpers.h"
#include "ToolPane.h"
#include "ToolTheme.h"
#include "UiTextFieldWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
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

    void
    styleToolField(gts::ui::UiWidgetContext& context, const gts::ui::UiTextFieldWidget& field, bool invalid = false);

    enum class ToolButtonStyle
    {
        Action,
        Row,
        Section,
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

    struct ToolListSectionDesc
    {
        std::string  title;
        UiLayoutSpec   stackLayout  = toolui::rect(0.050f, 0.0f, 0.900f, 1.0f);
        float          headerHeightPixels = 52.0f;
        float          rowHeightPixels    = 34.0f;
        float          headerScale  = ToolTheme::headerTextScale;
        float          rowTextScale = ToolTheme::bodyTextScale;
    };

    class ToolListSection
    {
        public:
        void
        build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const ToolListSectionDesc& desc);
        void sync(gts::ui::UiWidgetContext& context, const std::vector<ToolSelectableRowData>& rowData);
        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event);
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
