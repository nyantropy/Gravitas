#include "WorldPanes.h"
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
        desc.headerLayout   = toolui::rect(0.050f, 0.030f, 0.430f, 0.040f);
        desc.countLayout    = toolui::rect(0.500f, 0.032f, 0.450f, 0.034f);
        desc.stackLayout    = toolui::rect(0.050f, 0.092f, 0.900f, 0.500f);
        desc.previousLayout = toolui::rect(0.050f, 0.620f, 0.430f, 0.050f);
        desc.nextLayout     = toolui::rect(0.520f, 0.620f, 0.430f, 0.050f);
        desc.rowHeight      = 0.043f;
        desc.rowGap         = 0.006f;
        desc.headerScale    = ToolTheme::headerTextScale;
        desc.rowTextScale   = ToolTheme::bodyTextScale;
        desc.showCount      = true;
        desc.showPager      = true;
        scenes.build(context, content(), font, desc);
    }

    void SceneBrowserPane::update(gts::ui::UiWidgetContext& context,
                                  const ToolShellView&      view,
                                  const UiLayoutSpec&       layout,
                                  bool                      visible)
    {
        updateRoot(context, layout, visible);
        std::vector<ToolSelectableRowData> rows;
        rows.reserve(view.scenes.size());
        for (const ToolSceneRow& scene : view.scenes)
        {
            ToolSelectableRowData row;
            row.primary  = scene.label;
            row.enabled  = !scene.active;
            row.selected = scene.active;
            rows.push_back(std::move(row));
        }
        const bool hasPrevious = visible && view.sceneOffset > 0;
        const bool hasNext     = visible && view.sceneOffset + view.scenes.size() < view.sceneTotal;
        scenes.sync(context,
                    visible,
                    rows,
                    pageText(view.sceneOffset, view.scenes.size(), view.sceneTotal),
                    hasPrevious,
                    hasNext);
    }

    void SceneBrowserPane::onEvent(gts::ui::UiWidgetContext& context,
                                   UiEvent&                  event,
                                   ToolCommandQueue&         commands,
                                   const ToolShellView&      view)
    {
        scenes.onEvent(context, event);

        if (scenes.consumePreviousPressed())
            commands.push({ToolCommandType::ScenePagePrevious});
        if (scenes.consumeNextPressed())
            commands.push({ToolCommandType::ScenePageNext});

        size_t rowIndex = 0;
        if (scenes.consumeRowPressed(rowIndex) && rowIndex < view.scenes.size())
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
