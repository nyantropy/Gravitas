#include "AssetPanes.h"
#include "NodeInspector.h"
#include "UiSurfaceMetrics.h"
#include <string>
#include <set>
#include <algorithm>
#include <utility>
#include "ToolPaneBase.h"

namespace gts::tools
{
    namespace
    {
        struct ProjectFilter
        {
            const char* prefix;
            const char* label;
            const char* icon;
        };
        constexpr std::array filters{ProjectFilter{"", "All assets", "objects/grid"},
                                     ProjectFilter{"model:", "Models", "objects/cube"},
                                     ProjectFilter{"prefab:", "Prefabs", "objects/prefab"},
                                     ProjectFilter{"particle:", "Particle effects", "objects/effect"},
                                     ProjectFilter{"marker:", "Markers", "objects/marker"},
                                     ProjectFilter{"material:", "Materials", "objects/material"},
                                     ProjectFilter{"texture:", "Textures", "objects/texture"},
                                     ProjectFilter{"light:", "Lights", "objects/light"}};
    } // namespace

    AssetBrowserPane::AssetBrowserPane()
        : ToolPaneBase({ToolPaneId::AssetBrowser, ToolDockArea::Bottom, "Project", true, true, true})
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
        const auto header = dockRow(context, content(), UiDockEdge::Top, ToolDockSettings::ProjectHeader);
        auto       arrow  = button("", toolui::rect(.005f, .17f, .035f, .76f), ToolTheme::buttonTextScale);
        arrow.layout.constraints.preferredWidth      = {UiLayoutUnit::Pixels, 32};
        arrow.layout.constraints.horizontalAlignment = UiLayoutAlignment::Start;
        arrow.accessibilityName                      = "Project browser";
        toggle.build(context, header, arrow, gts::ui::UiDisclosureStyle::BottomPane);
        auto add              = button("+", toolui::rect(.045f, .17f, .044f, .76f), ToolTheme::headerTextScale);
        add.accessibilityName = "Create or import";
        create.build(context, header, add);
        search.build(context, header, font, "Search project", toolui::rect(.097f, .14f, .368f, .82f));
        static_assert(filters.size() == std::tuple_size_v<decltype(kinds)>);
        for (size_t i = 0; i < kinds.size(); ++i)
            kinds[i].build(context,
                           header,
                           font,
                           toolui::rect(.48f + i * .041f, .17f, .038f, .76f),
                           filters[i].label,
                           filters[i].icon);
        folders.build(context, header, toolDropdown(font, "Folder", toolui::rect(.811f, .17f, .183f, .76f)));
        body        = context.ui.createNode(context.surface, UiNodeType::Container, content());
        column.dock = UiDockEdge::Fill;
        context.ui.setLayout(context.surface, body, column);
        const auto caption = dockRow(context, body, UiDockEdge::Top, ToolDockSettings::ProjectCaption);
        info.build(context,
                   caption,
                   label("", toolui::rect(.009f, 0, .98f, 1), ToolTheme::mutedText, ToolTheme::smallTextScale));
        gts::ui::UiScrollViewDesc viewport;
        viewport.wheelStepPixels = ToolDockSettings::ProjectRow;
        viewport.indicatorColor  = ToolTheme::focus;
        scroll.build(context, body, viewport);
        grid = context.ui.createNode(context.surface, UiNodeType::Container, scroll.root());
        gts::ui::setWidgetState(context, grid, true, true, false);
    }

    void AssetBrowserPane::showCreationMenu(gts::ui::UiWidgetContext& context)
    {
        static const std::array<gts::ui::UiContextMenuItem, 6> choices{{{static_cast<uint32_t>(ResourceType::Prefab),
                                                                         "Prefab",
                                                                         true,
                                                                         false,
                                                                         "objects/prefab",
                                                                         ToolTheme::addAction},
                                                                        {static_cast<uint32_t>(ResourceType::Material),
                                                                         "Material",
                                                                         true,
                                                                         false,
                                                                         "objects/material",
                                                                         ToolTheme::addAction},
                                                                        {static_cast<uint32_t>(ResourceType::Effect),
                                                                         "Particle Effect",
                                                                         true,
                                                                         false,
                                                                         "objects/effect",
                                                                         ToolTheme::addAction},
                                                                        {static_cast<uint32_t>(ResourceType::Folder),
                                                                         "Folder",
                                                                         true,
                                                                         false,
                                                                         "objects/folder",
                                                                         ToolTheme::addAction},
                                                                        {static_cast<uint32_t>(ResourceType::Model),
                                                                         "Import Model",
                                                                         true,
                                                                         true,
                                                                         "objects/cube",
                                                                         ToolTheme::addAction},
                                                                        {static_cast<uint32_t>(ResourceType::Texture),
                                                                         "Import Texture",
                                                                         true,
                                                                         false,
                                                                         "objects/texture",
                                                                         ToolTheme::addAction}}};
        const auto bounds = context.document.findNode(create.root())->computedLayout.bounds;
        creationMenu.open(
            context, {bounds.x, bounds.y + bounds.height}, "Create or import", choices, toolMenuStyle(font));
    }

    void AssetBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        search.sync(context, view.assetSearch, visible && view.projectOpen);
        for (size_t i = 0; i < kinds.size(); ++i)
            kinds[i].sync(context, visible && view.projectOpen, i == activeFilter);
        if (!visible)
        {
            creationMenu.destroy(context);
            tileMenu.destroy(context);
            dialog.close(context);
            return;
        }
        if (view.shortcut == ToolCommandType::RequestCreate)
        {
            if (view.createPurpose == CreatePurpose::Standalone)
                showCreationMenu(context);
            else
                dialog.open(context,
                            font,
                            folder,
                            false,
                            view.createPurpose,
                            view.pivots,
                            view.textureSelected ? ResourceType::Texture : ResourceType::Model);
        }
        creationMenu.sync(context);
        dialog.sync(context);
        syncToolButton(context, create, true, "+", true, false, ToolButtonStyle::Add);

        gts::ui::setWidgetState(context, body, view.projectOpen, view.projectOpen, false);
        syncToolButton(context, toggle, true, "", true, false, ToolButtonStyle::Row);
        toggle.sync(context, view.projectOpen);

        gts::ui::setWidgetState(context, folders.root(), view.projectOpen, view.projectOpen, view.projectOpen);
        if (!view.projectOpen)
        {
            tileMenu.destroy(context);
            return;
        }
        if (view.contextMenuTarget != UI_INVALID_HANDLE)
        {
            for (size_t i = 0; i < tiles.size(); ++i)
            {
                const auto button = tiles[i].button.root();
                if (button != view.contextMenuTarget &&
                    !context.document.isDescendantOf(view.contextMenuTarget, button))
                    continue;
                const auto& entry = rows[i];
                selected          = entry.id;
                lastClick         = {};
                const bool add    = entry.kind == ObjectKind::Light || entry.id.starts_with("marker:");
                const gts::ui::UiContextMenuItem item{
                    0, add ? "Add" : "Edit", true, false, "", add ? ToolTheme::addAction : ToolTheme::inspectAction};
                tileMenu.open(context, view.contextMenuPosition, entry.primary, {&item, 1}, toolMenuStyle(font));
                break;
            }
        }
        std::set<std::string> paths;
        rows.clear();
        const ToolSelectableRowData* selection = nullptr;
        for (const auto& entry : view.assets)
        {
            if (!entry.folder.empty())
                paths.insert(entry.folder);
            if (!entry.id.starts_with(filters[activeFilter].prefix) || (!folder.empty() && entry.folder != folder))
                continue;
            auto& row    = rows.emplace_back(entry);
            row.selected = entry.id == selected;
            if (row.selected)
                selection = &entry;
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
        if (!selection)
            tileMenu.destroy(context);
        tileMenu.sync(context);
        std::string hint;
        if (rows.empty())
            hint = "No results. Try clearing search or choosing All folders.";
        else if (selection)
        {
            hint = selection->primary + "   /   " + selection->secondary;
            if (!selection->folder.empty())
                hint += "   /   " + selection->folder;
            if (!selection->dragKey.empty())
                hint += selection->id.starts_with("texture:")    ? "   |   Drag onto a matching texture field"
                        : selection->id.starts_with("material:") ? "   |   Drag onto the model to assign"
                                                                 : "   |   Drag into the viewport to place";
            if (!selection->usage.empty())
                hint += "   |   " + selection->usage;
        }
        else
        {
            hint = std::to_string(rows.size()) + (rows.size() == 1 ? " resource" : " resources");
            if (view.activeWorkspace == ToolWorkspace::World || view.isolated)
                hint += "    |    Drag models, prefabs, lights or FX into the viewport";
            hint += "    |    Right-click for actions or double-click";
        }
        info.setText(context, hint);

        const auto& metrics = context.document.surfaceMetrics();
        auto        cells   = toolui::rect(.005f, 0, .985f, 1);
        cells.layoutMode    = UiLayoutMode::Grid;
        cells.gridColumns   = std::max(1, metrics.pixelWidth() / 144);
        cells.gridRows      = std::max(1, (static_cast<int>(rows.size()) + cells.gridColumns - 1) / cells.gridColumns);
        cells.gridColumnGap = metrics.normalizedWidth(6);
        cells.gridRowGap    = metrics.normalizedHeight(6);
        const int available =
            view.docks[ProjectDock].pixels - ToolDockSettings::ProjectHeader - ToolDockSettings::ProjectCaption;
        const int rowHeight               = std::clamp((available + 1) / 2, 72, ToolDockSettings::ProjectRow);
        cells.constraints.preferredHeight = {UiLayoutUnit::Pixels, static_cast<float>(rowHeight * cells.gridRows - 6)};
        context.ui.setLayout(context.surface, grid, cells);
        const auto key = rows.empty() ? std::string{} : rows.front().id;
        if (firstKey != key)
        {
            scroll.setContentOffset(context, {});
            firstKey = key;
        }
        while (tiles.size() > rows.size())
        {
            tiles.back().button.destroy(context);
            tiles.pop_back();
        }
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row  = rows[i];
            auto        item = gts::ui::fillLayout();
            item.gridColumn  = static_cast<int>(i) % cells.gridColumns;
            item.gridRow     = static_cast<int>(i) / cells.gridColumns;
            if (i == tiles.size())
            {
                auto& tile        = tiles.emplace_back();
                auto  desc        = toolButton(font, "", item, ToolTheme::smallTextScale, UiHorizontalAlign::Center);
                desc.semanticRole = UiSemanticRole::ListItem;
                desc.labelLayout  = toolui::rect(.025f, .69f, .95f, .30f);
                tile.button.build(context, grid, desc);
                tile.thumbnail.build(context, tile.button.root(), image(toolui::rect(.04f, .035f, .92f, .65f)));
                tile.icon.build(context, tile.button.root(), toolui::rect(.32f, .11f, .36f, .5f));
            }
            auto& tile = tiles[i];
            context.ui.setLayout(context.surface, tile.button.root(), item);
            syncToolButton(
                context, tile.button, true, row.primary, true, row.selected, ToolButtonStyle::Action, row.warning);
            const bool preview = !row.thumbnail.empty();
            tile.thumbnail.setVisible(context, preview);
            gts::ui::setWidgetState(context, tile.icon.root(), !preview, false, false);
            if (preview)
            {
                UiImageData picture;
                picture.imageAsset = row.thumbnail;
                picture.colorSpace = row.thumbnailSpace;
                picture.fitInside  = true;
                context.ui.setPayload(context.surface, tile.thumbnail.root(), picture);
            }
            else
            {
                const auto type = std::ranges::find_if(filters,
                                                       [&](const ProjectFilter& filter)
                                                       {
                                                           return *filter.prefix && row.id.starts_with(filter.prefix);
                                                       });
                const auto tint = row.kind == ObjectKind::Effect  ? ToolTheme::curveViolet
                                  : row.kind == ObjectKind::Light ? ToolTheme::curveYellow
                                  : row.id.starts_with("marker:") ? ToolTheme::success
                                  : row.id.starts_with("prefab:") ? ToolTheme::focus
                                                                  : ToolTheme::icon;
                tile.icon.sync(context, type == filters.end() ? "objects/cube" : type->icon, tint);
            }
            UiDragSourceDesc drag;
            drag.enabled       = !row.dragKey.empty();
            drag.allowDrop     = row.dragKey.starts_with("texture:");
            drag.payload.type  = drag.allowDrop ? "project.texture" : "world.asset";
            drag.payload.label = row.dragKey;
            context.ui.registerDragSource(context.surface, tile.button.root(), drag);
        }
    }

    void AssetBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        if (dialog.onEvent(context, event, commands))
            return;
        if (tileMenu.valid())
        {
            tileMenu.onEvent(context, event);
            if (tileMenu.consumeAction())
                activateTile(commands);
            return;
        }
        if (creationMenu.valid())
        {
            creationMenu.onEvent(context, event);
            if (const auto action = creationMenu.consumeAction())
                dialog.open(context,
                            font,
                            folder,
                            view.canPlace && !view.prefabSelected,
                            CreatePurpose::Standalone,
                            {},
                            static_cast<ResourceType>(*action));
            return;
        }
        create.onEvent(context, event);
        if (create.consumePressed())
        {
            showCreationMenu(context);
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
                showCreationMenu(context);
                return;
            }
            const auto item = std::ranges::find(options, *choice, &gts::ui::UiDropdownOption::value);
            if (item != options.end())
                folder = *choice ? item->label : "";
        }
        search.onEvent(context, event, commands, ToolCommandType::FilterAssets);
        for (size_t i = 0; i < kinds.size(); ++i)
        {
            kinds[i].button.onEvent(context, event);
            if (kinds[i].button.consumePressed())
            {
                activeFilter = i;
                firstKey.clear();
            }
        }
        scroll.onEvent(context, event);
        for (size_t i = 0; i < tiles.size(); ++i)
        {
            auto& button = tiles[i].button;
            if (!button.contains(event))
                continue;
            button.onEvent(context, event);
            if (button.consumePressed())
            {
                const auto now    = std::chrono::steady_clock::now();
                const bool launch = event.type == UiEventType::NavigationSubmit ||
                                    (selected == rows[i].id && now - lastClick < std::chrono::milliseconds(400));
                selected          = rows[i].id;
                lastClick         = launch ? std::chrono::steady_clock::time_point{} : now;
                if (launch)
                    activateTile(commands);
            }
            break;
        }
    }

    void AssetBrowserPane::activateTile(ToolCommandQueue& commands) const
    {
        const auto row = std::ranges::find(rows, selected, &ToolSelectableRowData::id);
        if (row == rows.end())
            return;
        if (row->kind == ObjectKind::Light)
        {
            ToolCommand add(ToolCommandType::AddNode);
            add.uintValue = NodeInspector::PointLightOption;
            commands.push(std::move(add));
            return;
        }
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
        creationMenu.destroy(context);
        tileMenu.destroy(context);
        dialog.close(context);
        create.destroy(context);
        folders.destroy(context);
        toggle.destroy(context);
        tiles.clear();
        scroll.destroy(context);
        info.destroy(context);
        search.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
