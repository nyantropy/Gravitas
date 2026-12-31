#include "ObjectMenu.h"

#include <algorithm>
#include <array>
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
        target                                                 = row.entity;
        name                                                   = row.nodeName;
        prefab                                                 = row.prefab;
        const bool                                      linked = row.kind == ObjectKind::Prefab;
        const std::array<gts::ui::UiContextMenuItem, 1> definition{
            {{static_cast<uint32_t>(prefab.empty() ? ToolCommandType::RenameDocument : ToolCommandType::LoadDocument),
              "Rename prefab",
              true,
              false,
              "common/rename",
              ToolTheme::changeAction}}};
        const std::array<gts::ui::UiContextMenuItem, 4> items{{{static_cast<uint32_t>(ToolCommandType::RenameNode),
                                                                linked ? "Rename placement" : "Rename",
                                                                true,
                                                                false,
                                                                "common/rename",
                                                                ToolTheme::changeAction},
                                                               {static_cast<uint32_t>(ToolCommandType::DuplicateNode),
                                                                "Duplicate",
                                                                true,
                                                                false,
                                                                "common/duplicate",
                                                                ToolTheme::addAction},
                                                               {static_cast<uint32_t>(ToolCommandType::GroupNode),
                                                                "Group",
                                                                true,
                                                                false,
                                                                "objects/folder",
                                                                ToolTheme::addAction},
                                                               {static_cast<uint32_t>(ToolCommandType::RemoveNode),
                                                                "Remove",
                                                                true,
                                                                true,
                                                                "common/remove",
                                                                ToolTheme::deleteAction}}};
        UiRectData                                      panel;
        panel.color           = ToolTheme::viewportOverlay;
        panel.borderColor     = ToolTheme::border;
        panel.borderThickness = ToolTheme::panelBorderWidth;
        panel.cornerRadius    = ToolTheme::overlayRadius;
        panel.usePixelMetrics = true;
        popup.open(context,
                   position,
                   name,
                   row.documentRoot ? std::span<const gts::ui::UiContextMenuItem>(definition)
                                    : std::span<const gts::ui::UiContextMenuItem>(items),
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

    bool ObjectMenu::onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommand& command)
    {
        if (!popup.valid())
            return false;
        popup.onEvent(context, event);
        const auto action = popup.consumeAction();
        if (!action)
            return true;
        command.type      = static_cast<ToolCommandType>(*action);
        command.uintValue = target.id;
        command.value     = name;
        if (command.type == ToolCommandType::LoadDocument)
        {
            command.value     = prefab;
            command.boolValue = true;
        }
        return true;
    }

    void ObjectMenu::close(gts::ui::UiWidgetContext& context)
    {
        popup.destroy(context);
        target = INVALID_ENTITY;
        name.clear();
        prefab.clear();
    }
} // namespace gts::tools
