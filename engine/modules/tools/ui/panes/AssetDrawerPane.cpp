#include "AssetDrawerPane.h"

#include <algorithm>
#include <string>
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::tools
{
    AssetDrawerPane::AssetDrawerPane()
        : ToolPaneBase({ToolPaneId::AssetDrawer, ToolDockArea::Center, "Assets", true, false, false})
    {
    }

    void AssetDrawerPane::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);
        toggle.build(context, content(), button("Show assets", gts::ui::fillLayout(), ToolTheme::buttonTextScale));
        body = context.ui.createNode(context.surface, UiNodeType::Container, content());
        context.ui.setLayout(context.surface, body, gts::ui::fillLayout());
        const auto searchArea = context.ui.createNode(context.surface, UiNodeType::Container, body);
        auto       column     = toolui::rect(.18f, 0, .34f, .29f);
        column.layoutMode     = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, searchArea, column);
        search.build(context, searchArea, font, "Search assets");
        hint.build(context,
                   body,
                   label("",
                         toolui::rect(.53f, 0, .285f, .29f),
                         ToolTheme::mutedText,
                         ToolTheme::bodyTextScale,
                         UiHorizontalAlign::Center));
        previous.build(context, body, button("Prev", toolui::rect(.82f, .055f, .08f, .18f), ToolTheme::bodyTextScale));
        next.build(context, body, button("Next", toolui::rect(.91f, .055f, .08f, .18f), ToolTheme::bodyTextScale));
    }

    void AssetDrawerPane::update(gts::ui::UiWidgetContext& context,
                                 const ToolShellView&      view,
                                 const UiLayoutSpec&,
                                 bool visible)
    {
        const auto& metrics = context.document.surfaceMetrics();
        const float width   = view.viewportWidth * metrics.pixelWidth();
        const float height  = (view.drawerOpen ? 194.f : 48.f) / metrics.pixelHeight();
        const float span    = view.drawerOpen ? view.viewportWidth : 144.f / metrics.pixelWidth();
        updateRoot(context,
                   toolui::rect(view.viewportX, view.viewportY + view.viewportHeight - height, span, height),
                   visible);
        if (!visible)
            return;

        context.ui.setLayout(context.surface,
                             toggle.root(),
                             view.drawerOpen ? toolui::rect(.01f, .055f, .16f, .18f)
                                             : toolui::rect(.05f, .14f, .9f, .72f));
        syncToolButton(context, toggle, true, view.drawerOpen ? "Hide assets" : "Show assets", true, view.drawerOpen);
        gts::ui::setWidgetState(context, body, view.drawerOpen, view.drawerOpen, false);
        if (!view.drawerOpen)
            return;

        search.sync(context, view.assetSearch);
        if (filter != view.assetSearch)
        {
            filter = view.assetSearch;
            page   = 0;
        }
        const size_t columns = std::max(1, static_cast<int>(width / 146.f));
        const size_t pages   = (view.assets.size() + columns - 1) / columns;
        page                 = std::min(page, pages ? pages - 1 : 0);
        const size_t first   = page * columns;
        const size_t count   = std::min(columns, view.assets.size() - first);
        syncToolButton(context, previous, true, "Prev", page > 0, false);
        syncToolButton(context, next, true, "Next", page + 1 < pages, false);
        hint.setText(context,
                     count ? "Drag into World    " + std::to_string(page + 1) + " / " + std::to_string(pages)
                           : "No matching assets");

        while (tiles.size() > count)
        {
            tiles.back().button.destroy(context);
            tiles.pop_back();
        }
        for (size_t i = 0; i < count; ++i)
        {
            const auto& row    = view.assets[first + i];
            const auto  layout = toolui::rect((i + .04f) / columns, .29f, .92f / columns, .665f);
            if (i == tiles.size())
            {
                auto& tile = tiles.emplace_back();
                tile.button.build(context, body, button("", layout, ToolTheme::bodyTextScale));
                tile.image.build(context, tile.button.root(), image(toolui::rect(.05f, .04f, .90f, .64f)));
                tile.caption.build(context,
                                   tile.button.root(),
                                   label("",
                                         toolui::rect(.04f, .68f, .92f, .31f),
                                         ToolTheme::text,
                                         ToolTheme::bodyTextScale,
                                         UiHorizontalAlign::Center));
            }
            auto& tile = tiles[i];
            context.ui.setLayout(context.surface, tile.button.root(), layout);
            syncToolButton(context, tile.button, true, "", !row.warning, false);
            tile.caption.setText(context, row.id.starts_with("prefab:") ? "Prefab / " + row.primary : row.primary);
            UiImageData picture;
            picture.imageAsset = row.thumbnail;
            picture.fitInside  = true;
            context.ui.setPayload(context.surface, tile.image.root(), picture);
            tile.image.setVisible(context, !row.thumbnail.empty());
            UiDragSourceDesc drag;
            drag.enabled       = !row.warning;
            drag.allowDrop     = false;
            drag.payload.type  = "world.asset";
            drag.payload.label = row.id;
            context.ui.registerDragSource(context.surface, tile.button.root(), drag);
        }
    }

    void AssetDrawerPane::onEvent(gts::ui::UiWidgetContext& context,
                                  UiEvent&                  event,
                                  ToolCommandQueue&         commands,
                                  const ToolShellView&      view)
    {
        toggle.onEvent(context, event);
        if (toggle.consumePressed())
            commands.push(ToolCommandType::ToggleAssetDrawer);
        if (!view.drawerOpen)
            return;
        search.onEvent(context, event, commands, ToolCommandType::FilterAssets);
        previous.onEvent(context, event);
        next.onEvent(context, event);
        if (previous.consumePressed() && page)
            --page;
        if (next.consumePressed())
            ++page;
    }

    void AssetDrawerPane::destroy(gts::ui::UiWidgetContext& context)
    {
        tiles.clear();
        search.destroy(context);
        previous.destroy(context);
        next.destroy(context);
        hint.destroy(context);
        toggle.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
