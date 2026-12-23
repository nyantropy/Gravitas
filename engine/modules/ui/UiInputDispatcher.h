#pragma once

#include <cstdint>
#include <vector>

#include "UiDragDropManager.h"
#include "UiEvent.h"
#include "UiFocusManager.h"
#include "UiInteraction.h"
#include "UiModalManager.h"
#include "UiNavigationGraph.h"
#include "UiTypes.h"

class UiInputDispatcher
{
    public:
    const UiDispatchResult& dispatch(UiDocument&         document,
                                     UiFocusManager&     focusManager,
                                     UiModalManager&     modalManager,
                                     UiNavigationGraph&  navigationGraph,
                                     UiDragDropManager&  dragDropManager,
                                     const UiInputFrame& input,
                                     bool                enabled,
                                     UiSurfaceId         surfaceId = UI_DEFAULT_SURFACE,
                                     uint64_t            frameId   = 0);

    void leaveSurface(UiDocument& document, UiFocusManager& focus, UiVec2 pointer, bool clearFocus);

    const UiDispatchResult&     dispatchResult() const;
    UiInteractionResult         interactionResult() const;
    const std::vector<UiEvent>& events() const;

    void clear();
    void pruneMissingHandles(const UiDocument& document);

    private:
    UiEvent
         makeEvent(const UiDocument& document, UiEventType type, UiHandle target, const UiDispatchResult& result) const;
    void assignLayers(const UiDocument& document, UiDispatchResult& result) const;

    UiDispatchResult     lastDispatch;
    std::vector<UiEvent> generatedEvents;
    uint64_t             dispatchSequence = 0;
};
