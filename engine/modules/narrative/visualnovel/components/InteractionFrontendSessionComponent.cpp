#include "InteractionFrontendSessionComponent.h"

namespace gts::vn
{
    bool InteractionFrontendSessionComponent::isInteractionViewActive() const
    {
        return active && mode != InteractionFrontendMode::None && mode != InteractionFrontendMode::Dialogue;
    }

    void InteractionFrontendSessionComponent::clear()
    {
        active = false;
        mode   = InteractionFrontendMode::None;
        npcId.clear();
        npcName.clear();
        merchantId.clear();
        speakerName.clear();
        feedbackText.clear();
        ++revision;
    }
} // namespace gts::vn
