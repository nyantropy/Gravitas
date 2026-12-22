#include "AssetPanes.h"
#include <string>
#include <utility>
#include "ToolPaneBase.h"

namespace gts::tools
{
    AssetBrowserPane::AssetBrowserPane()
        : ToolPaneBase({ToolPaneId::AssetBrowser, ToolDockArea::Left, "Assets", false, false, true})
    {
    }

    void AssetBrowserPane::build(gts::ui::UiWidgetContext& context,
                                 UiHandle                  parent,
                                 BitmapFont*               font,
                                 const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolListSectionDesc desc;
        desc.title          = "Assets";
        assets.build(context, content(), font, desc);
    }

    void AssetBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (visible)
            assets.sync(context, view.assets);
    }

    void AssetBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        assets.onEvent(context, event);

        size_t rowIndex = 0;
        if (assets.consumeRowPressed(rowIndex) && rowIndex < view.assets.size())
        {
            ToolCommand command;
            command.type  = ToolCommandType::SelectAsset;
            command.value = view.assets[rowIndex].id;
            commands.push(std::move(command));
        }
    }

    void AssetBrowserPane::destroy(gts::ui::UiWidgetContext& context)
    {
        assets.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
