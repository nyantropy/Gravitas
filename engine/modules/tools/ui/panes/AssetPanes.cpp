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

        ToolListSectionDesc list;
        auto                column = list.stackLayout;
        column.layoutMode          = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, content(), column);

        search.build(context, content(), font, "Search assets");
        const auto row = dockRow(context, content(), UiDockEdge::Top, 38);
        for (size_t i = 0; i < kinds.size(); ++i)
            kinds[i].build(
                context, row, button("", toolui::rect(i / 3.f + .01f, .03f, .315f, .91f), ToolTheme::bodyTextScale));
        list.title              = "Assets";
        list.stackLayout        = {};
        list.headerHeightPixels = 34.0f;
        assets.build(context, content(), font, list);
    }

    void AssetBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
            return;

        search.sync(context, view.assetSearch);
        syncToolButton(context, kinds[0], true, "All", true, view.assetSearch.empty());
        syncToolButton(context, kinds[1], true, "Models", true, view.assetSearch == "model:");
        syncToolButton(context, kinds[2], true, "Prefabs", true, view.assetSearch == "prefab:");
        assets.sync(context, view.assets);
    }

    void AssetBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        search.onEvent(context, event, commands, ToolCommandType::FilterAssets);
        for (size_t i = 0; i < kinds.size(); ++i)
        {
            kinds[i].onEvent(context, event);
            if (kinds[i].consumePressed())
            {
                ToolCommand filter(ToolCommandType::FilterAssets);
                filter.value = i == 0 ? "" : i == 1 ? "model:" : "prefab:";
                commands.push(std::move(filter));
            }
        }
        assets.onEvent(context, event);

        size_t rowIndex = 0;
        if (assets.consumeRowPressed(rowIndex) && rowIndex < view.assets.size())
        {
            ToolCommand command;
            command.type  = view.assets[rowIndex].secondary == "Effect" ? ToolCommandType::OpenParticleEffect
                                                                        : ToolCommandType::SelectAsset;
            command.value = view.assets[rowIndex].id;
            commands.push(std::move(command));
        }
    }

    void AssetBrowserPane::destroy(gts::ui::UiWidgetContext& context)
    {
        for (auto& kind : kinds)
            kind.destroy(context);
        assets.destroy(context);
        search.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
