#include "AssetPanes.h"
#include "ToolStringUtils.h"
#include <string>
#include <set>
#include <algorithm>
#include <utility>
#include "ToolPaneBase.h"

namespace gts::tools
{
    AssetBrowserPane::AssetBrowserPane()
        : ToolPaneBase({ToolPaneId::AssetBrowser, ToolDockArea::Left, "Project", true, true, true})
    {
    }

    void AssetBrowserPane::build(gts::ui::UiWidgetContext& context,
                                 UiHandle                  parent,
                                 BitmapFont*               font,
                                 const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        auto column       = gts::ui::fillLayout();
        column.layoutMode = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, content(), column);
        auto header = dockRow(context, content(), UiDockEdge::Top, 38);
        toggle.build(context, header, button("", toolui::rect(.01f, .03f, .38f, .93f), ToolTheme::buttonTextScale));
        create.build(
            context, header, button("Create", toolui::rect(.40f, .03f, .31f, .93f), ToolTheme::buttonTextScale));
        open.build(context, header, button("Open", toolui::rect(.72f, .03f, .27f, .93f), ToolTheme::buttonTextScale));
        body        = context.ui.createNode(context.surface, UiNodeType::Container, content());
        column.dock = UiDockEdge::Fill;
        context.ui.setLayout(context.surface, body, column);
        search.build(context, body, font, "Search project");
        auto row = dockRow(context, body, UiDockEdge::Top, 34);
        for (size_t i = 0; i < kinds.size(); ++i)
            kinds[i].build(
                context, row, button("", toolui::rect(i / 6.f + .003f, .03f, .161f, .94f), ToolTheme::smallTextScale));
        auto location = dockRow(context, body, UiDockEdge::Top, 36);
        folders.build(context, location, toolDropdown(font, "Folder", toolui::rect(.01f, .03f, .98f, .94f)));
        ToolListSectionDesc list;
        list.title              = "Resources";
        list.stackLayout        = {};
        list.headerHeightPixels = 27;
        list.rowHeightPixels    = 38;
        assets.build(context, body, font, list);
    }

    void AssetBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
        {
            dialog.close(context);
            return;
        }
        if (view.shortcut == ToolCommandType::RequestCreate)
            dialog.open(context, font, folder, view.canPlace && !view.prefabSelected, view.createPurpose, view.pivots);
        dialog.sync(context);
        syncToolButton(context, create, true, "Create", true, false);

        gts::ui::setWidgetState(context, body, view.projectOpen, view.projectOpen, false);
        syncToolButton(context, toggle, true, view.projectOpen ? "-  Project" : "+  Project", true, view.projectOpen);
        syncToolButton(context, open, view.projectOpen, "Open", false, false);
        if (!view.projectOpen)
            return;
        search.sync(context, view.assetSearch);
        constexpr std::array labels{"All", "Model", "Prefab", "FX", "Marks", "Mat"};
        constexpr std::array keys{"", "model:", "prefab:", "particle:", "marker:", "material:"};
        for (size_t i = 0; i < kinds.size(); ++i)
            syncToolButton(context, kinds[i], true, labels[i], true, view.assetSearch == keys[i]);
        std::set<std::string> paths;
        rows.clear();
        std::string usage;
        bool        canOpen = false;
        for (const auto& entry : view.assets)
        {
            if (!entry.folder.empty())
                paths.insert(entry.folder);
            if (!folder.empty() && entry.folder != folder)
                continue;
            auto& row    = rows.emplace_back(entry);
            row.selected = entry.id == selected;
            if (row.selected)
            {
                canOpen = true;
                usage   = row.usage;
            }
        }
        options         = {{0, "All folders"}};
        uint32_t choice = 0;
        if (!folder.empty())
            paths.insert(folder);
        for (const auto& path : paths)
        {
            const auto index = static_cast<uint32_t>(options.size());
            if (folder == path)
                choice = index;
            options.push_back({index, path});
        }
        if (!folder.empty() && folder != "Markers" && !folder.starts_with("Runtime"))
            options.insert(options.begin() + 1, {UINT32_MAX, "+ Create or import here"});
        folders.sync(context, options, choice);
        syncToolButton(context, open, true, "Open", canOpen, false);
        assets.sync(context, rows, usage.empty() ? "Resources" : toolui::compact(usage, 29));
    }

    void AssetBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        if (dialog.onEvent(context, event, commands))
            return;
        create.onEvent(context, event);
        if (create.consumePressed())
        {
            dialog.open(context, font, folder, view.canPlace && !view.prefabSelected, view.createPurpose, view.pivots);
            return;
        }
        toggle.onEvent(context, event);
        if (toggle.consumePressed())
            commands.push(ToolCommandType::ToggleProject);
        if (!view.projectOpen)
            return;
        folders.onEvent(context, event);
        if (const auto choice = folders.consumeSelection())
        {
            if (*choice == UINT32_MAX)
            {
                dialog.open(
                    context, font, folder, view.canPlace && !view.prefabSelected, view.createPurpose, view.pivots);
                return;
            }
            const auto item = std::ranges::find(options, *choice, &gts::ui::UiDropdownOption::value);
            if (item != options.end())
                folder = *choice ? item->label : "";
        }
        search.onEvent(context, event, commands, ToolCommandType::FilterAssets);
        for (size_t i = 0; i < kinds.size(); ++i)
        {
            kinds[i].onEvent(context, event);
            if (kinds[i].consumePressed())
            {
                ToolCommand          filter(ToolCommandType::FilterAssets);
                constexpr std::array keys{"", "model:", "prefab:", "particle:", "marker:", "material:"};
                filter.value = keys[i];
                folder.clear();
                commands.push(std::move(filter));
            }
        }
        open.onEvent(context, event);
        assets.onEvent(context, event);
        bool   launch = open.consumePressed();
        size_t index  = 0;
        if (assets.consumeRowPressed(index) && index < rows.size())
        {
            const auto now = std::chrono::steady_clock::now();
            launch         = selected == rows[index].id && now - lastClick < std::chrono::milliseconds(400);
            selected       = rows[index].id;
            lastClick      = now;
        }
        if (!launch)
            return;
        const auto row = std::ranges::find(rows, selected, &ToolSelectableRowData::id);
        if (row == rows.end())
            return;
        if (selected.starts_with("marker:"))
        {
            ToolCommand command(ToolCommandType::EditMarker);
            command.value     = "add";
            command.target.id = selected.substr(7);
            commands.push(std::move(command));
            return;
        }
        ToolCommand command(row->kind == ObjectKind::Effect ? ToolCommandType::OpenParticleEffect
                                                            : ToolCommandType::SelectAsset);
        command.value = row->id;
        commands.push(std::move(command));
    }

    void AssetBrowserPane::destroy(gts::ui::UiWidgetContext& context)
    {
        for (auto& kind : kinds)
            kind.destroy(context);
        dialog.close(context);
        create.destroy(context);
        folders.destroy(context);
        open.destroy(context);
        toggle.destroy(context);
        assets.destroy(context);
        search.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
