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
    } // namespace

    ObjectBrowserPane::ObjectBrowserPane()
        : ToolPaneBase({ToolPaneId::ObjectBrowser, ToolDockArea::Left, "Objects", true, false, false})
    {
    }

    void ObjectBrowserPane::build(gts::ui::UiWidgetContext& context,
                                  UiHandle                  parent,
                                  BitmapFont*               font,
                                  const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolListSectionDesc desc;
        auto                column = desc.stackLayout;
        column.layoutMode          = UiLayoutMode::Dock;
        context.ui.setLayout(context.surface, content(), column);
        document = dockRow(context, content(), UiDockEdge::Top, 38);
        frame.build(
            context, document, button("Frame", toolui::rect(.01f, .06f, .30f, .88f), ToolTheme::smallTextScale));
        scope.build(context,
                    document,
                    label("", toolui::rect(.01f, .06f, .64f, .88f), ToolTheme::text, ToolTheme::smallTextScale));
        save.build(context, document, button("Save", toolui::rect(.66f, .06f, .33f, .88f), ToolTheme::bodyTextScale));
        UiLayoutSpec filter;
        filter.dock                        = UiDockEdge::Top;
        filter.constraints.preferredHeight = {UiLayoutUnit::Pixels, 44};
        search.build(context, content(), font, "Search objects", filter);
        const auto actionRow = dockRow(context, content(), UiDockEdge::Top, 42);
        nodeActions.build(context, actionRow, toolDropdown(font, "Add", toolui::rect(.01f, .05f, .52f, .90f)));
        extract.build(
            context, actionRow, button("Save prefab", toolui::rect(.55f, .05f, .44f, .90f), ToolTheme::smallTextScale));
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
        desc.stackLayout.dock   = UiDockEdge::Fill;
        list.build(context, content(), font, desc);
    }

    void ObjectBrowserPane::update(gts::ui::UiWidgetContext& context,
                                   const ToolShellView&      view,
                                   const UiLayoutSpec&       layout,
                                   bool                      visible)
    {
        updateRoot(context, layout, visible);
        search.sync(context, view.hierarchySearch, visible);
        if (!visible || view.confirmLoad)
            menu.close(context);
        if (!visible)
        {
            dialog.close(context);
            return;
        }

        if (view.confirmLoad)
            dialog.open(context, font, *view.confirmLoad, discardChanges);
        if (view.renameDocument)
            dialog.open(context, font, *view.renameDocument, renameDocument);
        dialog.sync(context);
        nodeActions.sync(context, view.additions, 0);
        syncToolButton(context, extract, true, "Save prefab", view.canExtract, false, ToolButtonStyle::Add);
        if (view.contextMenuTarget != UI_INVALID_HANDLE)
        {
            const auto row = list.rowAt(context.document, view.contextMenuTarget);
            if (row && *row < view.objects.size())
                menu.open(context, font, view.contextMenuPosition, view.objects[*row]);
        }
        menu.sync(context, view.objects);
        gts::ui::setWidgetState(context, pager, view.pages > 1, view.pages > 1, false);
        pageButtons.sync(context, 0, true, "Prev", view.page > 0, false);
        pageButtons.sync(context, 1, true, "Next", view.page + 1 < view.pages, false);
        page.setText(context, std::to_string(view.page + 1) + " / " + std::to_string(view.pages));
        gts::ui::setWidgetState(context, document, view.hasDocument, view.hasDocument, false);
        std::string name = view.documentName.empty() ? "Untitled" : view.documentName;
        if (!view.isolated)
            name = "World / " + name;
        if (view.documentDirty)
            name += " *";
        scope.setVisible(context, !view.isolated);
        scope.setText(context, name);
        syncToolButton(context, frame, view.isolated, "Frame", true, false, ToolButtonStyle::Inspect);
        syncToolButton(context,
                       save,
                       true,
                       view.documentName.empty() ? "Save as" : "Save",
                       view.hasDocument,
                       false,
                       view.documentName.empty() ? ToolButtonStyle::Add : ToolButtonStyle::Change);
        list.sync(context, view.objects, "Objects", view.objectCount);
    }

    void ObjectBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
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
        frame.onEvent(context, event);
        if (frame.consumePressed())
            commands.push(ToolCommandType::FrameSelection);
        search.onEvent(context, event, commands, ToolCommandType::FilterHierarchy);
        extract.onEvent(context, event);
        if (extract.consumePressed())
        {
            ToolCommand request(ToolCommandType::RequestCreate);
            request.target.purpose = CreatePurpose::Extract;
            commands.push(std::move(request));
            return;
        }
        nodeActions.onEvent(context, event);
        if (const auto option = nodeActions.consumeSelection(); option && *option)
        {
            ToolCommand add(ToolCommandType::AddNode);
            if (*option >= 1000000)
            {
                add.type      = ToolCommandType::EditMarker;
                add.value     = "add";
                add.target.id = view.markerCatalog->types.at(*option - 1000000).id;
            }
            add.uintValue = *option;
            commands.push(std::move(add));
            return;
        }
        if (event.type == UiEventType::DragDrop && event.dragPayload.type == "hierarchy.node")
        {
            if (const auto row = list.rowAt(context.document, event.dragTarget); row && *row < view.objects.size())
            {
                ToolCommand move(ToolCommandType::ReparentNode);
                move.boolValue = true;
                move.index     = event.dragPayload.id;
                move.uintValue = view.objects[*row].entity.id;
                commands.push(std::move(move));
            }
            return;
        }
        pageButtons.onEvent(context, event);
        const bool previous = pageButtons.consumePressed(0);
        if (previous || pageButtons.consumePressed(1))
        {
            ToolCommand command(ToolCommandType::HierarchyPage);
            command.index = previous ? view.page - 1 : view.page + 1;
            commands.push(std::move(command));
            return;
        }
        save.onEvent(context, event);
        if (save.consumePressed())
            commands.push(ToolCommandType::SaveDocument);
        list.onEvent(context, event);
        size_t      row    = 0;
        const auto& rows   = view.objects;
        const bool  toggle = list.consumeToggle(row);
        if ((!toggle && !list.consumeRowPressed(row)) || row >= rows.size())
            return;
        const auto& item = rows[row];
        if (!item.prefab.empty() && (toggle ? !item.expanded && view.hierarchySearch.empty() : item.depth > 0))
        {
            ToolCommand command(ToolCommandType::LoadDocument);
            command.value     = item.prefab;
            command.uintValue = item.entity.id;
            changeDocument(std::move(command));
            return;
        }
        const bool expand = toggle || item.kind == ObjectKind::Generated;
        if (!expand && item.kind == ObjectKind::Grid && item.expandable && !item.expanded)
        {
            ToolCommand open(ToolCommandType::ToggleObject);
            open.uintValue = item.entity.id;
            commands.push(std::move(open));
        }
        ToolCommand command(expand ? ToolCommandType::ToggleObject : ToolCommandType::SelectEntity);
        command.uintValue = item.entity.id;
        command.boolValue = view.additive;
        command.index     = view.range ? 1 : 0;
        commands.push(std::move(command));
    }

    void ObjectBrowserPane::destroy(gts::ui::UiWidgetContext& context)
    {
        frame.destroy(context);
        search.destroy(context);
        list.destroy(context);
        pageButtons.destroy(context);
        page.destroy(context);
        dialog.close(context);

        nodeActions.destroy(context);
        extract.destroy(context);
        menu.close(context);
        scope.destroy(context);
        save.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
