#pragma once

#include "UiCompositionTypes.h"
#include "UiInteraction.h"
#include "VNDialogueUiConfig.h"
#include "VNPresentationState.h"

class UiSystem;

namespace gts::vn
{
    class VNDialogueView
    {
        public:
        UiCompositionId mount(UiSystem& ui, UiSurfaceId surface, const VNDialogueUiConfig& config);
        int             consumeChoice(UiSystem& ui);
        void            present(UiSystem& ui, VNPresentationState presentation);

        private:
        UiCompositionId composition = UI_INVALID_COMPOSITION;
    };
} // namespace gts::vn
