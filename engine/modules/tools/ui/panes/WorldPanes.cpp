#include "WorldPanes.h"
#include <string>
#include <utility>
#include <vector>
#include "ToolPaneBase.h"

namespace gts::tools
{
    SceneBrowserPane::SceneBrowserPane()
        : ToolPaneBase({ToolPaneId::SceneBrowser, ToolDockArea::Left, "Scenes", true, false, 0})
    {
    }

    void SceneBrowserPane::build(gts::ui::UiWidgetContext& context,
                                 UiHandle                  parent,
                                 BitmapFont*               font,
                                 const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolListSectionDesc desc;
        desc.title          = "Scenes";
        desc.showCount      = true;
        desc.wheelStepPixels = desc.rowHeight.value + DefaultEditorTheme.spacing.rowGapPixels;
        scenes.build(context, content(), font, desc);
    }

    void SceneBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
            return;

        std::vector<ToolSelectableRowData> rows;
        rows.reserve(view.scenes.size());
        for (const ToolSceneRow& scene : view.scenes)
        {
            ToolSelectableRowData row;
            row.primary  = scene.label;
            row.selected = scene.active;
            rows.push_back(std::move(row));
        }
        scenes.sync(context, visible, rows, std::to_string(rows.size()));
    }

    void SceneBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        scenes.onEvent(context, event);

        size_t rowIndex = 0;
        if (scenes.consumeRowPressed(rowIndex) && rowIndex < view.scenes.size() && !view.scenes[rowIndex].active)
        {
            ToolCommand command;
            command.type  = ToolCommandType::LoadScene;
            command.value = view.scenes[rowIndex].id;
            commands.push(std::move(command));
        }
    }

    void SceneBrowserPane::destroy(gts::ui::UiWidgetContext& context)
    {
        scenes.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
