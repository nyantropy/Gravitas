#include "VNDialogueComposition.h"

#include <utility>

namespace gts::vn
{
    VNDialogueComposition::VNDialogueComposition(VNDialogueUiConfig           inConfig,
                                                 const VNRuntime&             inRuntime,
                                                 const VNContinuePromptState& inContinuePrompt)
        : config(std::move(inConfig)), runtime(inRuntime), continuePrompt(inContinuePrompt)
    {
    }

    void VNDialogueComposition::build(UiCompositionContext& context)
    {
        handles = VNDialogueUi::build(context, config);
    }

    void VNDialogueComposition::update(UiCompositionContext& context)
    {
        VNDialogueUi::sync(context, handles, config, runtime, continuePrompt);
    }

    void VNDialogueComposition::onEvent(UiCompositionContext& context, UiEvent& event)
    {
        if (event.phase != UiEventPhase::Target)
            return;

        const int choiceIndex = VNDialogueUi::handleChoiceEvent(context, handles, event);
        if (choiceIndex < 0)
            return;

        clickedChoiceIndex = choiceIndex;
        event.consume();
        event.preventDefault();
    }

    void VNDialogueComposition::destroy(UiCompositionContext& context)
    {
        VNDialogueUi::destroy(context, handles);
    }

    int VNDialogueComposition::consumeClickedChoiceIndex()
    {
        const int result   = clickedChoiceIndex;
        clickedChoiceIndex = -1;
        return result;
    }
} // namespace gts::vn
