#include "VNDialogueView.h"

#include <memory>
#include <utility>

#include "UiSystem.h"
#include "VNDialogueUi.h"

namespace gts::vn
{
    UiCompositionId VNDialogueView::mount(UiSystem& ui, UiSurfaceId surface, const VNDialogueUiConfig& config)
    {
        UiMountDesc desc;
        desc.name   = "vn-dialogue";
        composition = ui.mountComposition(surface, std::make_unique<VNDialogueUi>(config), desc);
        return composition;
    }

    int VNDialogueView::consumeChoice(UiSystem& ui)
    {
        auto* view = dynamic_cast<VNDialogueUi*>(ui.findComposition(composition));
        return view ? view->consumeClickedChoiceIndex() : -1;
    }

    void VNDialogueView::present(UiSystem& ui, VNPresentationState presentation)
    {
        auto* view = dynamic_cast<VNDialogueUi*>(ui.findComposition(composition));
        if (!view)
            return;
        view->presentation = std::move(presentation);
        ui.updateComposition(composition);
    }
} // namespace gts::vn
