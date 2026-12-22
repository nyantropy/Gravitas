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

        const UiHandle row = context.ui.createNode(context.surface, UiNodeType::Container, content());
        UiLayoutSpec   rowLayout;
        rowLayout.dock                        = UiDockEdge::Top;
        rowLayout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 56.0f};
        context.ui.setLayout(context.surface, row, rowLayout);
        gts::ui::setWidgetState(context, row, true, true, false);

        auto field                          = gts::ui::fillLayout();
        field.constraints.verticalAlignment = UiLayoutAlignment::Center;
        field.constraints.preferredHeight   = {UiLayoutUnit::Pixels, list.rowHeightPixels};
        auto desc                           = button("Search assets", field, ToolTheme::bodyTextScale);
        desc.accessibilityName              = "Search assets";
        search.build(context, row, desc);
        auto reset        = field;
        reset.anchorMin.x = 0.78f;
        clear.build(context, row, button("Clear", reset, ToolTheme::buttonTextScale));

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

        const bool filtered = !view.assetSearch.empty();
        auto       field    = context.document.findNode(search.root())->layout;
        field.anchorMax.x   = filtered ? 0.75f : 1.0f;
        context.ui.setLayout(context.surface, search.root(), field);
        search.sync(context, view.assetSearch);
        styleToolField(context, search);
        syncToolButton(context, clear, filtered, "Clear", true, false);
        assets.sync(context, view.assets);
    }

    void AssetBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        search.onEvent(context, event);
        if (search.consumeTextChanged())
        {
            ToolCommand command(ToolCommandType::FilterAssets);
            command.value = search.text();
            commands.push(std::move(command));
            return;
        }

        clear.onEvent(context, event);
        if (clear.consumePressed())
        {
            commands.push(ToolCommandType::FilterAssets);
            return;
        }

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
        clear.destroy(context);
        search.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
