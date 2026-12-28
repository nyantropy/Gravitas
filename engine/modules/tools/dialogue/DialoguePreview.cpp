#include "DialoguePreview.h"

#include <algorithm>
#include <utility>

#include "DialogueEditorSession.h"
#include "ToolPaneWidgets.h"
#include "UiSystem.h"
#include "VNDialogueUiConfig.h"

namespace gts::tools
{
    DialoguePreview::DialoguePreview(UiSystem& ui, UiSurfaceId surface, const DialogueDraft& draft, BitmapFont& inFont)
        : font(inFont)
    {
        auto graph      = draft.document.graph;
        graph.startNode = draft.selection;
        // Every route is inspectable. This runtime has no handlers or world.
        vn::VNDialogueUiConfig config;
        auto&                  capacity = config.profile.interactionLayout.choiceStack.maxChoices;
        for (auto& [id, node] : graph.nodes)
        {
            capacity = std::max(capacity, node.choices.size());
            for (auto& choice : node.choices)
                choice.conditions.clear();
        }
        dialogue.start(std::move(graph));

        const auto backdrop = ui.createNode(surface, UiNodeType::Rect, ui.getRoot(surface));
        ui.setLayout(surface, backdrop, gts::ui::fillLayout());
        toolui::setRectPayload(ui, surface, backdrop, ToolTheme::barBackground);
        config.font               = &font;
        config.showContinuePrompt = false;
        view.mount(ui, surface, config);
    }

    void DialoguePreview::update(UiCompositionContext& context)
    {
        ui::UiWidgetContext widgets(context);
        const bool continuation = dialogue.getVisibleChoices().empty() && playback.mode != vn::DialogueMode::Ambient;
        syncToolButton(widgets, next, continuation, "Continue", playback.acceptsInput(dialogue), false);
        syncToolButton(widgets, stop, true, "Stop  /  Esc", true, false);
    }

    void DialoguePreview::build(UiCompositionContext& context)
    {
        ui::UiWidgetContext widgets(context);
        context.ui.setLayout(context.surface, context.root, ui::fillLayout());
        UiModalDesc modal;
        modal.owner           = context.root;
        modal.dismissOnCancel = false;
        context.ui.pushModal(context.surface, modal);
        stop.build(
            widgets,
            context.root,
            toolButton(&font, "Stop  /  Esc", toolui::rect(.012f, .02f, .115f, .045f), ToolTheme::buttonTextScale));
        next.build(widgets,
                   context.root,
                   toolButton(&font, "Continue", toolui::rect(.134f, .02f, .11f, .045f), ToolTheme::buttonTextScale));
    }

    void DialoguePreview::onEvent(UiCompositionContext& context, UiEvent& event)
    {
        if (event.phase != UiEventPhase::Target)
            return;
        if (event.type == UiEventType::NavigationCancel)
        {
            closing = true;
            event.consume();
            return;
        }
        ui::UiWidgetContext widgets(context);
        stop.onEvent(widgets, event);
        next.onEvent(widgets, event);
        closing |= stop.consumePressed();
        advance |= next.consumePressed();
    }

    bool DialoguePreview::tick(UiSystem& ui, DialogueDraft& draft, float dt)
    {
        if (closing || !dialogue.isActive())
            return false;
        // Remember the destination before entry. Immediate ends clear the runtime cursor during entry.
        const int  selected = view.consumeChoice(ui);
        const bool ready    = playback.acceptsInput(dialogue);
        if (ready && selected >= 0)
        {
            const auto& choices = dialogue.getVisibleChoices();
            const auto  index   = static_cast<std::size_t>(selected);
            if (index < choices.size())
            {
                if (!choices[index].targetNode.empty())
                    draft.selection = choices[index].targetNode;
                dialogue.selectChoice(index);
            }
        }
        else if (playback.autoAdvance(dialogue) || (ready && advance && dialogue.getVisibleChoices().empty()))
        {
            const auto& target = dialogue.getCurrentNode()->nextNode;
            if (!target.empty())
                draft.selection = target;
            dialogue.advance();
        }
        advance = false;
        if (!dialogue.isActive())
            return false;

        playback.update(runtime, dialogue, draft.presentation, dt);
        view.present(ui, playback.snapshot(runtime));
        return true;
    }
} // namespace gts::tools
