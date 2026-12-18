#pragma once

#include "UiComposition.h"
#include "VNDialogueUi.h"
#include "VNPresentationState.h"

namespace gts::vn
{
    class VNDialogueComposition : public UiComposition
    {
        public:
        VNDialogueComposition(VNDialogueUiConfig inConfig, const VNPresentationState& inPresentation);

        void build(UiCompositionContext& context) override;

        void update(UiCompositionContext& context) override;

        void onEvent(UiCompositionContext& context, UiEvent& event) override;

        void destroy(UiCompositionContext& context) override;

        int consumeClickedChoiceIndex();

        private:
        VNDialogueUiConfig         config;
        const VNPresentationState& presentation;
        VNDialogueUiHandles        handles;
        int                        clickedChoiceIndex = -1;
    };
} // namespace gts::vn
