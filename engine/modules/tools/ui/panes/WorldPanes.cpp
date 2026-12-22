#include "WorldPanes.h"
#include <array>
#include <string>
#include <utility>
#include "ToolPaneBase.h"

namespace gts::tools
{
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
                                                         {"Hierarchy", toolui::rect(0.30f, 0.16f, 0.38f, 0.72f)},
                                                         {"Details", toolui::rect(0.70f, 0.16f, 0.30f, 0.72f)}}});
        search.build(context, content(), font, "Search name or category");
        prefab = dockRow(context, content(), UiDockEdge::Bottom, 122);
        prefabLabel.build(context,
                          prefab,
                          label("Prefab", toolui::rect(0, 0, 1, 0.26f), ToolTheme::text, ToolTheme::headerTextScale));
        newPrefab.build(
            context, prefab, button("New", toolui::rect(0.75f, 0.28f, 0.25f, 0.28f), ToolTheme::bodyTextScale));
        auto field              = button("Prefab name", toolui::rect(0, 0.28f, 0.72f, 0.28f), ToolTheme::bodyTextScale);
        field.accessibilityName = "Prefab name";
        name.build(context, prefab, field);
        actions.build(context,
                      prefab,
                      font,
                      std::array<ToolToolbarButtonSlot, 3>{{{"Save", toolui::rect(0, 0.63f, 0.29f, 0.28f)},
                                                            {"Load", toolui::rect(0.315f, 0.63f, 0.29f, 0.28f)},
                                                            {"Remove", toolui::rect(0.63f, 0.63f, 0.37f, 0.28f)}}});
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
        if (!visible)
            return;

        const bool tree = view.hierarchy;
        tabs.sync(context, 0, true, "Scenes", true, !tree);
        tabs.sync(context, 1, true, view.prefabDirty ? "Hierarchy *" : "Hierarchy", true, tree && !view.details);
        tabs.sync(context, 2, true, "Details", view.canRemove, view.details);
        search.sync(context, view.hierarchySearch, tree && !view.details);
        gts::ui::setWidgetState(context, listPanel, !view.details, !view.details, false);
        gts::ui::setWidgetState(context, detailPanel, view.details, view.details, false);
        gts::ui::setWidgetState(context, attachmentRow, view.canAttach, view.canAttach, false);
        if (view.canAttach)
        {
            attachmentName.sync(context, view.attachmentName);
            styleToolField(context, attachmentName);
        }
        gts::ui::setWidgetState(context, prefab, tree, tree, false);
        gts::ui::setWidgetState(context, pager, tree && !view.details && view.pages > 1, tree, false);
        if (tree)
        {
            pageButtons.sync(context, 0, true, "Prev", view.page > 0, false);
            pageButtons.sync(context, 1, true, "Next", view.page + 1 < view.pages, false);
            page.setText(context, std::to_string(view.page + 1) + " / " + std::to_string(view.pages));
            prefabLabel.setText(context, view.prefabDirty ? "Prefab  /  Unsaved" : "Prefab");
            name.sync(context, view.prefabName);
            styleToolField(context, name);
            syncToolButton(context, newPrefab, true, "New", true, false);
            actions.sync(context, 0, true, "Save", view.hasPrefab && !view.prefabName.empty(), false);
            actions.sync(context, 1, true, "Load", !view.prefabName.empty(), false);
            actions.sync(context, 2, true, "Remove", view.canRemove, false);
        }
        if (view.details)
            inspector.sync(context, font, view.propertySections);
        else
            list.sync(context,
                      tree ? view.objects : view.scenes,
                      tree ? "Objects" : "Registered scenes",
                      tree ? view.objectCount : view.scenes.size());
    }

    void SceneBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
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
            pageButtons.onEvent(context, event);
            const bool previous = pageButtons.consumePressed(0);
            if (previous || pageButtons.consumePressed(1))
            {
                ToolCommand command(ToolCommandType::HierarchyPage);
                command.index = previous ? view.page - 1 : view.page + 1;
                commands.push(std::move(command));
                return;
            }
            newPrefab.onEvent(context, event);
            if (newPrefab.consumePressed())
                commands.push(ToolCommandType::NewPrefab);
            name.onEvent(context, event);
            if (name.consumeTextChanged())
            {
                ToolCommand command(ToolCommandType::NamePrefab);
                command.value = name.text();
                commands.push(std::move(command));
            }
            actions.onEvent(context, event);
            if (actions.consumePressed(0))
                commands.push(ToolCommandType::SavePrefab);
            if (actions.consumePressed(1))
                commands.push(ToolCommandType::LoadPrefab);
            if (actions.consumePressed(2))
                commands.push(ToolCommandType::RemovePart);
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
        if (!list.consumeRowPressed(row) || row >= rows.size() || rows[row].selected)
            return;
        ToolCommand command(view.hierarchy ? ToolCommandType::SelectEntity : ToolCommandType::LoadScene);
        command.uintValue = rows[row].entity.id;
        command.value     = rows[row].id;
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
        prefabLabel.destroy(context);
        newPrefab.destroy(context);
        name.destroy(context);
        actions.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
