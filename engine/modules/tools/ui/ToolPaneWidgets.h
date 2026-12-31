#pragma once

#include <optional>
#include <span>
#include <cstddef>
#include <string>
#include <vector>

#include "EngineToolUiHelpers.h"
#include "ToolPane.h"
#include "ToolTheme.h"
#include "UiDisclosureButtonWidget.h"
#include "UiDropdownWidget.h"
#include "UiIconWidget.h"
#include "UiContextMenuWidget.h"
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

    gts::ui::UiDropdownDesc toolDropdown(BitmapFont* font, const std::string& caption, const UiLayoutSpec& layout);

    void
    styleToolField(gts::ui::UiWidgetContext& context, const gts::ui::UiTextFieldWidget& field, bool invalid = false);

    enum class ToolButtonStyle
    {
        Action,
        Inspect,
        Add,
        Change,
        Delete,
        Row,
        MenuItem,
        Section,
        Tab
    };

    ToolButtonStyle        commandButtonStyle(const ToolCommand& command);
    gts::ui::UiButtonStyle toolButtonStyle(ToolButtonStyle style, bool warning = false);

    void syncToolButton(gts::ui::UiWidgetContext& context,
                        gts::ui::UiButtonWidget&  widget,
                        bool                      visible,
                        const std::string&        text,
                        bool                      enabled,
                        bool                      active,
                        ToolButtonStyle           style   = ToolButtonStyle::Action,
                        bool                      warning = false);

    gts::ui::UiContextMenuStyle toolMenuStyle(BitmapFont* font);
    UiHandle dockRow(gts::ui::UiWidgetContext& context, UiHandle parent, UiDockEdge edge, float height);

    class ToolIconButton
    {
        public:
        void                    build(gts::ui::UiWidgetContext& context,
                                      UiHandle                  parent,
                                      BitmapFont*               font,
                                      const UiLayoutSpec&       layout,
                                      const std::string&        label,
                                      const std::string&        icon);
        void                    sync(gts::ui::UiWidgetContext& context, bool visible, bool selected = false);
        void                    destroy(gts::ui::UiWidgetContext& context);
        gts::ui::UiButtonWidget button;

        private:
        gts::ui::UiPanelWidget tooltip;
        gts::ui::UiIconWidget  image;
        std::string            caption;
        std::string            symbol;
    };

    class ToolSearchField
    {
        public:
        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const std::string&        prompt,
                   const UiLayoutSpec&       layout);
        void sync(gts::ui::UiWidgetContext& context, const std::string& value, bool visible = true);
        void
        onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands, ToolCommandType type);
        void destroy(gts::ui::UiWidgetContext& context);

        private:
        UiHandle                   row = UI_INVALID_HANDLE;
        gts::ui::UiTextFieldWidget field;
        ToolIconButton             clear;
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
        bool consumeToggle();

        UiHandle root() const;

        void destroy(gts::ui::UiWidgetContext& context);

        private:
        gts::ui::UiButtonWidget           row;
        gts::ui::UiDisclosureButtonWidget disclosure;
        gts::ui::UiIconWidget             icon;
        BitmapFont*                       font = nullptr;
    };

    struct ToolListSectionDesc
    {
        std::string  title;
        UiLayoutSpec stackLayout        = toolui::rect(0.050f, 0.0f, 0.900f, 1.0f);
        float        headerHeightPixels = 52.0f;
        float        rowHeightPixels    = 34.0f;
        float        headerScale        = ToolTheme::headerTextScale;
        float        rowTextScale       = ToolTheme::bodyTextScale;
    };

    class ToolListSection
    {
        public:
        void
        build(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const ToolListSectionDesc& desc);
        void                  sync(gts::ui::UiWidgetContext&                 context,
                                   const std::vector<ToolSelectableRowData>& rowData,
                                   const std::string&                        title = {},
                                   std::optional<size_t>                     total = {});
        void                  onEvent(gts::ui::UiWidgetContext& context, UiEvent& event);
        std::optional<size_t> rowAt(const UiDocument& document, UiHandle target) const;
        bool                  consumeRowPressed(size_t& index);
        bool                  consumeToggle(size_t& index);
        void                  destroy(gts::ui::UiWidgetContext& context);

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

    class ToolToolbarRow
    {
        public:
        void build(gts::ui::UiWidgetContext&              context,
                   UiHandle                               parent,
                   BitmapFont*                            font,
                   std::span<const ToolToolbarButtonSlot> slots,
                   float                                  fontSizePixels = ToolTheme::buttonTextScale);

        void sync(gts::ui::UiWidgetContext& context,
                  size_t                    index,
                  bool                      visible,
                  const std::string&        text,
                  bool                      enabled,
                  bool                      active,
                  ToolButtonStyle           style = ToolButtonStyle::Action);

        void onEvent(gts::ui::UiWidgetContext& context, UiEvent& event);

        bool consumePressed(size_t index);

        void destroy(gts::ui::UiWidgetContext& context);

        private:
        std::vector<gts::ui::UiButtonWidget> buttons;
    };
} // namespace gts::tools
