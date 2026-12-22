#include "InspectorPanes.h"
#include <string>
#include "ToolPaneBase.h"
#include "ToolPropertyInspector.h"

namespace gts::tools
{
    PropertyInspectorPane::PropertyInspectorPane()
        : ToolPaneBase({ToolPaneId::PropertyInspector, ToolDockArea::Right, "Inspector", false, true, true})
    {
    }

    void PropertyInspectorPane::build(gts::ui::UiWidgetContext& context,
                                      UiHandle                  parent,
                                      BitmapFont*               font,
                                      const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);
        inspector.build(context, content(), toolui::rect(0.045f, 0.0f, 0.920f, 1.0f));
    }

    void PropertyInspectorPane::update(gts::ui::UiWidgetContext& context,
                                       const ToolShellView&      view,
                                       const UiLayoutSpec&       layout,
                                       bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (visible)
            inspector.sync(context, font, view.propertySections);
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
} // namespace gts::tools
