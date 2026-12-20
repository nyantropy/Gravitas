#pragma once

#include <cstddef>
#include <string>

#include "EngineToolUiHelpers.h"
#include "ToolPane.h"
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"

namespace gts::tools
{
    class ToolPaneBase : public ToolPane
    {
        public:
        const PaneDescriptor& descriptor() const override;
        UiHandle              root() const override;

        protected:
        explicit ToolPaneBase(PaneDescriptor descriptor);

        void buildRoot(gts::ui::UiWidgetContext& context,
                       UiHandle                  parent,
                       BitmapFont*               inFont,
                       const UiLayoutSpec&       layout,
                       UiColor                   color,
                       bool                      interactable);

        void updateRoot(gts::ui::UiWidgetContext& context, const UiLayoutSpec& layout, bool visible);

        void destroyRoot(gts::ui::UiWidgetContext& context);

        UiHandle content() const;

        gts::ui::UiLabelDesc label(const std::string&  text,
                                   const UiLayoutSpec& layout,
                                   UiColor             color,
                                   float               scale,
                                   UiHorizontalAlign   align    = UiHorizontalAlign::Left,
                                   int                 maxLines = 2) const;

        gts::ui::UiButtonDesc button(const std::string&  text,
                                     const UiLayoutSpec& layout,
                                     float               scale,
                                     UiHorizontalAlign   align = UiHorizontalAlign::Center) const;

        static gts::ui::UiImageDesc image(const UiLayoutSpec& layout);

        static void buildPanel(gts::ui::UiWidgetContext& context,
                               gts::ui::UiPanelWidget&   panel,
                               UiHandle                  parent,
                               const UiLayoutSpec&       layout,
                               UiColor                   color,
                               bool                      interactable = false,
                               bool                      framed       = false,
                               bool                      shadow       = false,
                               float                     cornerRadius = ToolTheme::radiusMedium);

        void syncButton(gts::ui::UiWidgetContext& context,
                        gts::ui::UiButtonWidget&  widget,
                        bool                      visible,
                        const std::string&        text,
                        bool                      enabled,
                        bool                      active);

        static std::string pageText(size_t offset, size_t visible, size_t total);

        static UiColor transparent();

        PaneDescriptor         paneDescriptor;
        BitmapFont*            font = nullptr;
        gts::ui::UiPanelWidget rootPanel;
    };

} // namespace gts::tools
