#include "ObjectMenu.h"

#include <algorithm>
#include <array>
#include <utility>
#include "ToolPaneWidgets.h"
#include "ToolTheme.h"

namespace gts::tools
{
    void ObjectMenu::open(gts::ui::UiWidgetContext&    context,
                          BitmapFont*                  font,
                          UiVec2                       position,
                          const ToolSelectableRowData& row)
    {
        if (row.nodeName.empty())
            return;
        target = row.entity;
        name   = row.nodeName;
        const std::array<gts::ui::UiContextMenuItem, 4> items{
            {{static_cast<uint32_t>(ToolCommandType::RenameNode), "Rename", !row.bound, false, "common/rename"},
             {static_cast<uint32_t>(ToolCommandType::DuplicateNode),
              "Duplicate",
              !row.bound || row.depth == 1,
              false,
              "common/duplicate"},
             {static_cast<uint32_t>(ToolCommandType::GroupNode), "Group", !row.bound, false, "objects/folder"},
             {static_cast<uint32_t>(ToolCommandType::RemoveNode),
              "Remove",
              !row.bound,
              true,
              "common/remove",
              ToolTheme::warning}}};
        UiRectData panel;
        panel.color           = ToolTheme::viewportOverlay;
        panel.borderColor     = ToolTheme::border;
        panel.borderThickness = ToolTheme::panelBorderWidth;
        panel.cornerRadius    = ToolTheme::overlayRadius;
        panel.usePixelMetrics = true;
        popup.open(context,
                   position,
                   row.bound ? name + " (required)" : name,
                   items,
                   {panel, toolButtonStyle(ToolButtonStyle::MenuItem), font, ToolTheme::bodyTextScale});
    }

    void ObjectMenu::sync(gts::ui::UiWidgetContext& context, std::span<const ToolSelectableRowData> rows)
    {
        if (!popup.valid())
            return;
        const auto row = std::ranges::find(rows, target, &ToolSelectableRowData::entity);
        if (row == rows.end() || row->nodeName != name)
            close(context);
        else
            popup.sync(context);
    }

    bool ObjectMenu::onEvent(gts::ui::UiWidgetContext& context,
                             UiEvent&                  event,
                             ToolCommandQueue&         commands,
                             ToolCommandDialog&        dialog,
                             BitmapFont*               font)
    {
        if (!popup.valid())
            return false;
        popup.onEvent(context, event);
        const auto action = popup.consumeAction();
        if (!action)
            return true;
        ToolCommand command(static_cast<ToolCommandType>(*action));
        command.uintValue = target.id;
        if (command.type == ToolCommandType::GroupNode || command.type == ToolCommandType::RenameNode)
        {
            const bool group = command.type == ToolCommandType::GroupNode;
            command.value    = group ? "Group" : name;
            dialog.open(context,
                        font,
                        std::move(command),
                        {group ? "Group object" : "Rename object",
                         group ? "Group name" : "Object name",
                         "Name",
                         group ? "Group" : "Rename"});
        }
        else
            commands.push(std::move(command));
        return true;
    }

    void ObjectMenu::close(gts::ui::UiWidgetContext& context)
    {
        popup.destroy(context);
        target = INVALID_ENTITY;
        name.clear();
    }
} // namespace gts::tools
