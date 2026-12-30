#include "WorldPanes.h"
#include <array>
#include <string>
#include <utility>
#include "ToolPaneBase.h"

namespace gts::tools
{
    namespace
    {
        const ToolCommandDialogDesc renameDocument{"Rename definition", "Display name", "Name", "Rename"};
        const ToolCommandDialogDesc discardChanges{
            "Discard unsaved changes?", "Choose Cancel to keep editing.", "", "Discard"};
    }

    SceneBrowserPane::SceneBrowserPane()
        : ToolPaneBase({ToolPaneId::SceneBrowser, ToolDockArea::Left, "Scenes", true, false, false})
    {
    }

    void SceneBrowserPane::build(gts::ui::UiWidgetContext& context,
                                 UiHandle                  parent,
                                 BitmapFont*               font,
                                 const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolListSectionDesc desc;
        auto                column = desc.stackLayout;
        column.layoutMode          = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, content(), column);
        const auto row = dockRow(context, content(), UiDockEdge::Top, 48);
        tabs.build(context,
                   row,
                   font,
                   std::array<ToolToolbarButtonSlot, 3>{{{"Scenes", toolui::rect(0, 0.16f, 0.28f, 0.72f)},
                                                         {"Objects", toolui::rect(0.30f, 0.16f, 0.38f, 0.72f)},
                                                         {"Details", toolui::rect(0.70f, 0.16f, 0.30f, 0.72f)}}});
        search.build(context, content(), font, "Search name or category");
        actionRow = dockRow(context, content(), UiDockEdge::Top, 42);
        nodeActions.build(
            context,
            actionRow,
            font,
            std::array<ToolToolbarButtonSlot, 2>{{{"+ Group", toolui::rect(0, 0.08f, 0.48f, 0.8f)},
                                                  {"+ Terrain", toolui::rect(0.52f, 0.08f, 0.48f, 0.8f)}}});
        placementRow = dockRow(context, content(), UiDockEdge::Top, 42);
        document = dockRow(context, content(), UiDockEdge::Bottom, 128);
        modes.build(context,
                    document,
                    font,
                    std::array<ToolToolbarButtonSlot, 3>{{{"Prefab", toolui::rect(0, 0, 0.29f, 0.26f)},
                                                          {"Scene", toolui::rect(0.315f, 0, 0.29f, 0.26f)},
                                                          {"Playtest", toolui::rect(0.63f, 0, 0.37f, 0.26f)}}});
        newDocument.build(
            context, document, button("New", toolui::rect(0.75f, 0.32f, 0.25f, 0.26f), ToolTheme::bodyTextScale));
        auto field              = button("File name", toolui::rect(0, 0.32f, 0.72f, 0.26f), ToolTheme::bodyTextScale);
        field.accessibilityName = "File name";
        name.build(context, document, field);
        actions.build(context,
                      document,
                      font,
                      std::array<ToolToolbarButtonSlot, 2>{{{"Save", toolui::rect(0, 0.64f, 0.48f, 0.26f)},
                                                            {"Load", toolui::rect(0.52f, 0.64f, 0.48f, 0.26f)}}});
        pager = dockRow(context, content(), UiDockEdge::Bottom, 46);
        pageButtons.build(context,
                          pager,
                          font,
                          std::array<ToolToolbarButtonSlot, 2>{{{"Prev", toolui::rect(0, 0.14f, 0.28f, 0.72f)},
                                                                {"Next", toolui::rect(0.72f, 0.14f, 0.28f, 0.72f)}}});
        page.build(context,
                   pager,
                   label("",
                         toolui::rect(0.28f, 0, 0.44f, 1),
                         ToolTheme::mutedText,
                         ToolTheme::bodyTextScale,
                         UiHorizontalAlign::Center));
        desc.stackLayout        = gts::ui::fillLayout();
        desc.headerHeightPixels = 34.0f;
        attachmentRow           = dockRow(context, content(), UiDockEdge::Top, 46);
        auto attachment =
            button("Attachment name (optional)", toolui::rect(0, 0.1f, 1, 0.8f), ToolTheme::bodyTextScale);
        attachment.accessibilityName = "Attachment name";
        attachmentName.build(context, attachmentRow, attachment);
        listPanel   = context.ui.createNode(context.surface, UiNodeType::Container, content());
        detailPanel = context.ui.createNode(context.surface, UiNodeType::Container, content());
        list.build(context, listPanel, font, desc);
        inspector.build(context, detailPanel, gts::ui::fillLayout());
    }

    void SceneBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        const bool showActions = visible && view.hierarchy && !view.details;
        if (!showActions || view.confirmLoad)
            menu.close(context);
        if (!visible)
            dialog.close(context);
        const bool canPlace = showActions && view.editingScene && view.prefabChoices.size() > 1;
        if (!canPlace && placement.valid())
            placement.destroy(context);
        if (!visible)
            return;

        if (view.confirmLoad)
            dialog.open(context, font, *view.confirmLoad, discardChanges);
        if (view.renameDocument)
            dialog.open(context, font, *view.renameDocument, renameDocument);
        dialog.sync(context);
        const bool tree = view.hierarchy;
        tabs.sync(context, 0, true, "Scenes", true, !tree);
        tabs.sync(context, 1, true, view.documentDirty ? "Objects *" : "Objects", true, tree && !view.details);
        tabs.sync(context, 2, true, "Details", view.canInspect, view.details);
        search.sync(context, view.hierarchySearch, showActions);
        gts::ui::setWidgetState(context, actionRow, showActions, showActions, false);
        if (showActions)
        {
            nodeActions.sync(context, 0, true, "+ Group", true, false);
            nodeActions.sync(context, 1, true, "+ Terrain", true, false);
            if (view.objectMenuTarget != UI_INVALID_HANDLE)
            {
                const auto row = list.rowAt(context.document, view.objectMenuTarget);
                if (row && *row < view.objects.size())
                    menu.open(context, font, view.objectMenuPosition, view.objects[*row]);
            }
            menu.sync(context, view.objects);
        }
        gts::ui::setWidgetState(context, placementRow, canPlace, canPlace, false);
        if (canPlace)
        {
            if (!placement.valid())
                placement.build(
                    context, placementRow, toolDropdown(font, "Place prefab", toolui::rect(0, 0.08f, 1, 0.8f)));
            placement.sync(context, view.prefabChoices, 0);
        }
        gts::ui::setWidgetState(context, listPanel, !view.details, !view.details, false);
        gts::ui::setWidgetState(context, detailPanel, view.details, view.details, false);
        gts::ui::setWidgetState(context, attachmentRow, view.canAttach, view.canAttach, false);
        if (view.canAttach)
        {
            attachmentName.sync(context, view.attachmentName);
            styleToolField(context, attachmentName);
        }
        gts::ui::setWidgetState(context, document, tree, tree, false);
        gts::ui::setWidgetState(context, pager, tree && !view.details && view.pages > 1, tree, false);
        if (tree)
        {
            pageButtons.sync(context, 0, true, "Prev", view.page > 0, false);
            pageButtons.sync(context, 1, true, "Next", view.page + 1 < view.pages, false);
            page.setText(context, std::to_string(view.page + 1) + " / " + std::to_string(view.pages));
            modes.sync(context, 0, true, "Prefab", true, !view.editingScene);
            modes.sync(context, 1, true, "Scene", true, view.editingScene);
            modes.sync(context, 2, true, "Playtest", view.hasDocument, false);
            name.sync(context, view.documentName);
            styleToolField(context, name);
            syncToolButton(context, newDocument, true, "New", true, false);
            actions.sync(context, 0, true, "Save", view.hasDocument && !view.documentName.empty(), false);
            actions.sync(context, 1, true, "Load", !view.documentName.empty(), false);
        }
        if (view.details)
            inspector.sync(context, font, view.propertySections);
        else
            list.sync(context,
                      tree ? view.objects : view.scenes,
                      tree ? "Scene objects" : "Registered scenes",
                      tree ? view.objectCount : view.scenes.size());
    }

    void SceneBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        if (dialog.onEvent(context, event, commands))
            return;
        const auto changeDocument = [&](ToolCommand command)
        {
            if (view.documentDirty)
                dialog.open(context, font, std::move(command), discardChanges);
            else
                commands.push(std::move(command));
        };
        ToolCommand action;
        if (menu.onEvent(context, event, action))
        {
            if (action.type == ToolCommandType::LoadDocument)
                changeDocument(std::move(action));
            else if (action.type == ToolCommandType::RenameDocument)
                dialog.open(context, font, std::move(action), renameDocument);
            else if (action.type == ToolCommandType::GroupNode || action.type == ToolCommandType::RenameNode)
            {
                const bool group = action.type == ToolCommandType::GroupNode;
                if (group)
                    action.value = "Group";
                dialog.open(context,
                            font,
                            std::move(action),
                            {group ? "Group object" : "Rename object",
                             group ? "Group name" : "Object name",
                             "Name",
                             group ? "Group" : "Rename"});
            }
            else if (action.type == ToolCommandType::RemoveNode || action.type == ToolCommandType::DuplicateNode)
                commands.push(std::move(action));
            return;
        }
        tabs.onEvent(context, event);
        for (size_t i = 0; i < 3; ++i)
        {
            if (tabs.consumePressed(i))
            {
                ToolCommand command(ToolCommandType::ShowHierarchy);
                command.index = i;
                commands.push(std::move(command));
                return;
            }
        }
        if (view.hierarchy)
        {
            search.onEvent(context, event, commands, ToolCommandType::FilterHierarchy);
            nodeActions.onEvent(context, event);
            if (nodeActions.consumePressed(0))
            {
                ToolCommand command(ToolCommandType::CreateGroup);
                command.value = "Group";
                dialog.open(context, font, std::move(command), {"Create group", "Group name", "Name", "Create"});
                return;
            }
            if (nodeActions.consumePressed(1))
                commands.push(ToolCommandType::CreateTerrain);
            if (placement.valid())
            {
                placement.onEvent(context, event);
                if (const auto choice = placement.consumeSelection();
                    choice && *choice && *choice < view.prefabChoices.size())
                {
                    ToolCommand command(ToolCommandType::PlacePrefab);
                    command.value = view.prefabChoices[*choice].label;
                    commands.push(std::move(command));
                }
            }
            modes.onEvent(context, event);
            if ((modes.consumePressed(0) && view.editingScene) || (modes.consumePressed(1) && !view.editingScene))
                changeDocument(ToolCommandType::SwitchDocument);
            if (modes.consumePressed(2))
                commands.push(ToolCommandType::Playtest);
            pageButtons.onEvent(context, event);
            const bool previous = pageButtons.consumePressed(0);
            if (previous || pageButtons.consumePressed(1))
            {
                ToolCommand command(ToolCommandType::HierarchyPage);
                command.index = previous ? view.page - 1 : view.page + 1;
                commands.push(std::move(command));
                return;
            }
            newDocument.onEvent(context, event);
            if (newDocument.consumePressed())
                changeDocument(ToolCommandType::NewDocument);
            name.onEvent(context, event);
            if (name.consumeTextChanged())
            {
                ToolCommand command(ToolCommandType::NameDocument);
                command.value = name.text();
                commands.push(std::move(command));
            }
            actions.onEvent(context, event);
            if (actions.consumePressed(0))
                commands.push(ToolCommandType::SaveDocument);
            if (actions.consumePressed(1))
                changeDocument(ToolCommandType::LoadDocument);
        }

        if (view.details)
        {
            if (view.canAttach)
            {
                attachmentName.onEvent(context, event);
                if (attachmentName.consumeTextChanged())
                {
                    ToolCommand command(ToolCommandType::NameAttachment);
                    command.value = attachmentName.text();
                    commands.push(std::move(command));
                }
            }
            inspector.onEvent(context, event, commands);
            return;
        }

        list.onEvent(context, event);
        size_t      row  = 0;
        const auto& rows = view.hierarchy ? view.objects : view.scenes;
        const bool  toggle = list.consumeToggle(row);
        if ((!toggle && !list.consumeRowPressed(row)) || row >= rows.size())
            return;
        const auto& item = rows[row];
        if (!view.hierarchy)
        {
            if (!item.selected)
            {
                ToolCommand command(ToolCommandType::LoadScene);
                command.value = item.id;
                changeDocument(std::move(command));
            }
            return;
        }

        if (!item.prefab.empty() && (toggle ? !item.expanded && view.hierarchySearch.empty() : item.depth > 0))
        {
            ToolCommand command(ToolCommandType::LoadDocument);
            command.value     = item.prefab;
            command.uintValue = item.entity.id;
            changeDocument(std::move(command));
            return;
        }
        const bool  expand = toggle || item.kind == ObjectKind::Generated;
        ToolCommand command(expand ? ToolCommandType::ToggleObject : ToolCommandType::SelectEntity);
        command.uintValue = item.entity.id;
        commands.push(std::move(command));
    }

    void SceneBrowserPane::destroy(gts::ui::UiWidgetContext& context)
    {
        tabs.destroy(context);
        search.destroy(context);
        list.destroy(context);
        inspector.destroy(context);
        attachmentName.destroy(context);
        pageButtons.destroy(context);
        page.destroy(context);
        dialog.close(context);
        if (placement.valid())
            placement.destroy(context);
        modes.destroy(context);
        nodeActions.destroy(context);
        menu.close(context);
        newDocument.destroy(context);
        name.destroy(context);
        actions.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
