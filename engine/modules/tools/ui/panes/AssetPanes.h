#pragma once

#include "ToolPaneBase.h"
#include "CreateResourceDialog.h"
#include <array>
#include <string>
#include <vector>
#include "UiIconWidget.h"
#include "UiContextMenuWidget.h"
#include "UiDisclosureButtonWidget.h"
#include <chrono>

namespace gts::tools
{
    class AssetBrowserPane final : public ToolPaneBase
    {
        public:
        AssetBrowserPane();

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;

        void onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     const ToolShellView&      view) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        void                                   activateTile(ToolCommandQueue& commands) const;
        void                                   showCreationMenu(gts::ui::UiWidgetContext& context);
        gts::ui::UiContextMenuWidget           creationMenu;
        CreateResourceDialog                   dialog;
        gts::ui::UiButtonWidget                create;
        std::array<ToolIconButton, 8>          kinds;
        size_t                                 activeFilter = 0;
        gts::ui::UiDisclosureButtonWidget      toggle;
        gts::ui::UiContextMenuWidget           tileMenu;
        gts::ui::UiDropdownWidget              folders;
        std::vector<gts::ui::UiDropdownOption> options;
        std::vector<ToolSelectableRowData>     rows;
        std::string                            folder;
        std::string                            selected;
        std::chrono::steady_clock::time_point  lastClick;
        UiHandle                               body = UI_INVALID_HANDLE;
        ToolSearchField                        search;
        struct Tile
        {
            gts::ui::UiButtonWidget button;
            gts::ui::UiImageWidget  thumbnail;
            gts::ui::UiIconWidget   icon;
        };
        std::vector<Tile>           tiles;
        gts::ui::UiLabelWidget      info;
        gts::ui::UiScrollViewWidget scroll;
        UiHandle                    grid = UI_INVALID_HANDLE;
        std::string                 firstKey;
    };
} // namespace gts::tools
