#include "ObjectMenu.h"

#include <algorithm>
#include <utility>
#include "ToolPaneWidgets.h"
#include "UiModalManager.h"
#include "UiSurfaceMetrics.h"
#include "UiSystem.h"

namespace gts::tools
{
    namespace
    {
        struct Action
        {
            const char*     label;
            ToolCommandType command;
        };

        constexpr Action actions[] = {{"Rename", ToolCommandType::RenameNode},
                                      {"Duplicate", ToolCommandType::DuplicateNode},
                                      {"Group", ToolCommandType::GroupNode},
                                      {"Remove", ToolCommandType::RemoveNode}};
    } // namespace

    void ObjectMenu::open(gts::ui::UiWidgetContext& context, BitmapFont* font, const ToolSelectableRowData& row)
    {
        target              = row.entity;
        name                = row.nodeName;
        const auto& input   = context.ui.dispatchResult();
        const auto& metrics = context.document.surfaceMetrics();
        const auto  width   = std::min(1.0f, 206.0f / metrics.pixelWidth());
        const auto  height  = std::min(1.0f, 188.0f / metrics.pixelHeight());
        overlay             = context.ui.createNode(context.surface, UiNodeType::Container, context.compositionRoot);
        context.ui.setLayout(context.surface, overlay, gts::ui::fillLayout());
        gts::ui::setWidgetState(context, overlay, true, true, true);
        const auto panel = context.ui.createNode(context.surface, UiNodeType::Rect, overlay);
        context.ui.setLayout(context.surface,
                             panel,
                             toolui::rect(std::clamp(input.pointerX, 0.f, 1.f - width),
                                          std::clamp(input.pointerY, 0.f, 1.f - height),
                                          width,
                                          height));
        toolui::setSurfacePayload(context.ui, context.surface, panel, toolui::SurfaceRole::Overlay);
        gts::ui::UiLabelWidget title;
        title.build(context,
                    panel,
                    toolLabel(font,
                              row.bound ? name + " (required)" : name,
                              toolui::rect(.065f, .01f, .87f, .18f),
                              ToolTheme::mutedText,
                              ToolTheme::bodyTextScale,
                              UiHorizontalAlign::Left,
                              1));
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            const auto& action  = actions[i];
            const bool  enabled = !row.bound || (row.depth == 1 && action.command == ToolCommandType::DuplicateNode);
            buttons[i].build(context,
                             panel,
                             toolButton(font,
                                        action.label,
                                        toolui::rect(.04f, .2f + .195f * i, .92f, .18f),
                                        ToolTheme::bodyTextScale,
                                        UiHorizontalAlign::Left));
            syncToolButton(context,
                           buttons[i],
                           true,
                           action.label,
                           enabled,
                           false,
                           ToolButtonStyle::Row,
                           action.command == ToolCommandType::RemoveNode);
        }
        UiModalDesc desc;
        desc.owner = overlay;
        if (!row.bound || row.depth == 1)
            desc.initialFocus = buttons[row.bound ? 1 : 0].root();
        desc.dismissOnCancel = false;
        modal                = context.ui.pushModal(context.surface, desc);
    }

    bool ObjectMenu::onEvent(gts::ui::UiWidgetContext& context,
                             UiEvent&                  event,
                             ToolCommandQueue&         commands,
                             ToolCommandDialog&        dialog,
                             BitmapFont*               font)
    {
        if (modal == UI_INVALID_MODAL)
            return false;
        if (event.consumed || event.phase != UiEventPhase::Target)
            return true;
        if (event.type == UiEventType::NavigationCancel ||
            (event.type == UiEventType::PointerClick && event.target == overlay))
        {
            close(context);
            event.consume();
            return true;
        }
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            buttons[i].onEvent(context, event);
            if (!buttons[i].consumePressed())
                continue;
            close(context);
            ToolCommand command(actions[i].command);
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
            event.consume();
            break;
        }
        return true;
    }

    void ObjectMenu::close(gts::ui::UiWidgetContext& context)
    {
        if (modal == UI_INVALID_MODAL)
            return;
        context.ui.popModal(context.surface, modal);
        for (auto& button : buttons)
            button.destroy(context);
        context.ui.removeNode(context.surface, overlay);
        modal   = UI_INVALID_MODAL;
        overlay = UI_INVALID_HANDLE;
    }
} // namespace gts::tools
