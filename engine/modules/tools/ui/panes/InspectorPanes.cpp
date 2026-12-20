#include "InspectorPanes.h"
#include <string>
#include "ToolPaneBase.h"
#include "ToolPropertyInspector.h"

namespace gts::tools
{
    PropertyInspectorPane::PropertyInspectorPane()
        : ToolPaneBase(
              {ToolPaneId::PropertyInspector, ToolDockArea::Right, "Inspector", true, true, 1, 0.420f, 0.640f, 0.420f})
    {
    }

    void PropertyInspectorPane::build(gts::ui::UiWidgetContext& context,
                                      UiHandle                  parent,
                                      BitmapFont*               font,
                                      const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);
        inspector.build(context, content(), font, toolui::rect(0.050f, 0.050f, 0.900f, 0.900f));
    }

    void PropertyInspectorPane::update(gts::ui::UiWidgetContext& context,
                                       const ToolShellView&      view,
                                       const UiLayoutSpec&       layout,
                                       bool                      visible)
    {
        updateRoot(context, layout, visible);
        inspector.sync(context, visible, view.propertySections);
    }

    void PropertyInspectorPane::onEvent(gts::ui::UiWidgetContext& context,
                                        UiEvent&                  event,
                                        ToolCommandQueue&         commands,
                                        const ToolShellView&)
    {
        inspector.onEvent(context, event, commands);
    }

    void PropertyInspectorPane::destroy(gts::ui::UiWidgetContext& context)
    {
        inspector.destroy(context);
        destroyRoot(context);
    }

    DiagnosticsPane::DiagnosticsPane()
        : ToolPaneBase({ToolPaneId::Diagnostics, ToolDockArea::Right, "Diagnostics", true, true, 2})
    {
    }

    void DiagnosticsPane::build(gts::ui::UiWidgetContext& context,
                                UiHandle                  parent,
                                BitmapFont*               font,
                                const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolInspectorSectionDesc desc;
        desc.title        = "Diagnostics";
        desc.headerLayout = toolui::rect(0.050f, 0.065f, 0.900f, 0.100f);
        desc.stackLayout  = toolui::rect(0.050f, 0.210f, 0.900f, 0.700f);
        desc.lineHeight   = 0.105f;
        desc.lineGap      = 0.020f;
        desc.titleScale   = ToolTheme::smallTextScale;
        diagnostics.build(context, content(), font, desc);
    }

    void DiagnosticsPane::update(gts::ui::UiWidgetContext& context,
                                 const ToolShellView&      view,
                                 const UiLayoutSpec&       layout,
                                 bool                      visible)
    {
        updateRoot(context, layout, visible);
        diagnostics.sync(context, visible, "Diagnostics", view.diagnostics);
    }

    void DiagnosticsPane::onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&, const ToolShellView&) {}

    void DiagnosticsPane::destroy(gts::ui::UiWidgetContext& context)
    {
        diagnostics.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
