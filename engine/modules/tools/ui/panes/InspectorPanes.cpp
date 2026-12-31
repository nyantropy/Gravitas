#include "InspectorPanes.h"
#include <utility>
#include "ToolPaneBase.h"
#include "ToolPropertyInspector.h"

namespace gts::tools
{
    PropertyInspectorPane::PropertyInspectorPane()
        : ToolPaneBase({ToolPaneId::PropertyInspector, ToolDockArea::Right, "Inspector", true, true, true})
    {
    }

    void PropertyInspectorPane::build(gts::ui::UiWidgetContext& context,
                                      UiHandle                  parent,
                                      BitmapFont*               font,
                                      const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);
        auto column       = toolui::rect(.035f, 0, .93f, 1);
        column.layoutMode = UiLayoutMode::Dock;
        const auto body   = context.ui.createNode(context.surface, UiNodeType::Container, content());
        context.ui.setLayout(context.surface, body, column);
        heading = dockRow(context, body, UiDockEdge::Top, 34);
        title.build(
            context, heading, label("Details", gts::ui::fillLayout(), ToolTheme::text, ToolTheme::bodyTextScale));
        attachmentRow   = dockRow(context, body, UiDockEdge::Top, 40);
        auto attachment = button("Attachment name (optional)", toolui::rect(0, .05f, 1, .9f), ToolTheme::bodyTextScale);
        attachment.accessibilityName = "Attachment name";
        attachmentName.build(context, attachmentRow, attachment);
        empty.build(context,
                    body,
                    label("Select an object to inspect",
                          gts::ui::fillLayout(),
                          ToolTheme::mutedText,
                          ToolTheme::bodyTextScale,
                          UiHorizontalAlign::Center));
        inspector.build(context, body, gts::ui::fillLayout());
    }

    void PropertyInspectorPane::update(gts::ui::UiWidgetContext& context,
                                       const ToolShellView&      view,
                                       const UiLayoutSpec&       layout,
                                       bool                      visible)
    {
        updateRoot(context, layout, visible);
        const bool editing = visible && (view.isolated || view.activeWorkspace == ToolWorkspace::World);
        gts::ui::setWidgetState(context, heading, editing, editing, false);
        empty.setVisible(context, editing && view.propertySections.empty());
        const bool attach = editing && view.canAttach;
        gts::ui::setWidgetState(context, attachmentRow, attach, attach, false);
        if (attach)
        {
            attachmentName.sync(context, view.attachmentName);
            styleToolField(context, attachmentName);
        }
        inspector.sync(context, font, view.propertySections, visible);
    }

    void PropertyInspectorPane::onEvent(gts::ui::UiWidgetContext& context,
                                        UiEvent&                  event,
                                        ToolCommandQueue&         commands,
                                        const ToolShellView&      view)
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
    }

    void PropertyInspectorPane::destroy(gts::ui::UiWidgetContext& context)
    {
        title.destroy(context);
        empty.destroy(context);
        attachmentName.destroy(context);
        inspector.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
