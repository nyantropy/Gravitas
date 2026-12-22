#include "ParticlePanes.h"
#include <utility>
#include <string>
#include "ToolPaneBase.h"

namespace gts::tools
{
    EffectHierarchyPane::EffectHierarchyPane()
        : ToolPaneBase({ToolPaneId::EffectHierarchy, ToolDockArea::Left, "Effect Hierarchy", false, true, false})
    {
    }

    void EffectHierarchyPane::build(gts::ui::UiWidgetContext& context,
                                    UiHandle                  parent,
                                    BitmapFont*               font,
                                    const UiLayoutSpec&       layout)
    {
        buildRoot(context, parent, font, layout, ToolTheme::paneBackground, true);

        ToolListSectionDesc section;
        section.headerHeightPixels = 42.0f;
        section.rowHeightPixels    = 30.0f;

        section.title       = "Effects";
        section.stackLayout = toolui::rect(0.05f, 0.0f, 0.92f, 0.40f);
        effects.build(context, content(), font, section);

        section.title       = "Emitters";
        section.stackLayout = toolui::rect(0.05f, 0.40f, 0.92f, 0.20f);
        emitters.build(context, content(), font, section);

        section.title       = "Modules";
        section.stackLayout = toolui::rect(0.05f, 0.60f, 0.92f, 0.40f);
        modules.build(context, content(), font, section);
    }

    void EffectHierarchyPane::update(gts::ui::UiWidgetContext& context,
                                     const ToolShellView&      view,
                                     const UiLayoutSpec&       layout,
                                     bool                      visible)
    {
        updateRoot(context, layout, visible);
        if (!visible)
            return;

        effects.sync(context, view.effects);
        emitters.sync(context, view.emitters);
        modules.sync(context, view.modules);
    }

    void EffectHierarchyPane::onEvent(gts::ui::UiWidgetContext& context,
                                      UiEvent&                  event,
                                      ToolCommandQueue&         commands,
                                      const ToolShellView&      view)
    {
        effects.onEvent(context, event);
        emitters.onEvent(context, event);
        modules.onEvent(context, event);

        size_t rowIndex = 0;
        if (effects.consumeRowPressed(rowIndex) && rowIndex < view.effects.size() && !view.effects[rowIndex].selected)
        {
            ToolCommand command;
            command.type  = ToolCommandType::OpenParticleEffect;
            command.value = view.effects[rowIndex].id;
            commands.push(std::move(command));
        }

        if (emitters.consumeRowPressed(rowIndex) && rowIndex < view.emitters.size())
        {
            ToolCommand command;
            command.type  = ToolCommandType::SelectEmitter;
            command.index = rowIndex;
            commands.push(command);
        }

        if (modules.consumeRowPressed(rowIndex) && rowIndex < view.modules.size())
        {
            ToolCommand command;
            command.type  = ToolCommandType::SelectModule;
            command.index = rowIndex;
            commands.push(command);
        }
    }

    void EffectHierarchyPane::destroy(gts::ui::UiWidgetContext& context)
    {
        effects.destroy(context);
        emitters.destroy(context);
        modules.destroy(context);
        destroyRoot(context);
    }
} // namespace gts::tools
