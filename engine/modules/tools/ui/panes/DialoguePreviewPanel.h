#pragma once

#include <vector>

#include "DialoguePreview.h"
#include "DialogueRules.h"
#include "UiWidget.h"

namespace gts::tools
{
    class DialoguePreviewPanel
    {
        public:
        explicit DialoguePreviewPanel(DialoguePreview& preview);
        void build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font);
        void sync(ui::UiWidgetContext& context,
                  const UiLayoutSpec&  left,
                  const UiLayoutSpec&  right,
                  const DialogueDraft* draft);
        bool edit(ui::UiWidgetContext& context, UiEvent& event, const DialogueDraft& draft);
        void restart(ui::UiWidgetContext& context, const DialogueDraft& draft);
        void destroy(ui::UiWidgetContext& context);

        private:
        DialoguePreview&                preview;
        DialogueRules                   setup;
        BitmapFont*                     font        = nullptr;
        UiHandle                        valuesPanel = UI_INVALID_HANDLE, storyPanel = UI_INVALID_HANDLE;
        ui::UiScrollViewWidget          valuesScroll, storyScroll;
        ui::UiStackWidget               values, story;
        ui::UiLabelWidget               stateTitle, state, actionsTitle, actions, current, speaker, body;
        ui::UiButtonWidget              initial;
        std::vector<ui::UiButtonWidget> choices;
    };
} // namespace gts::tools
