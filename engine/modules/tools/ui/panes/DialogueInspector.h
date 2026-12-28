#pragma once

#include <string>
#include <vector>

#include "DialogueEditorSession.h"
#include "DialogueRules.h"
#include "DialogueStaging.h"
#include "UiTextFieldWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
    class DialogueInspector
    {
        public:
        explicit DialogueInspector(const DialogueToolCatalog& catalog);
        void build(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font);
        void sync(ui::UiWidgetContext& context, const UiLayoutSpec& layout, const DialogueDraft* draft);
        bool edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft, glm::vec2 canvasSize);
        void destroy(ui::UiWidgetContext& context);

        private:
        struct ChoiceRow
        {
            UiHandle              root;
            ui::UiLabelWidget     target;
            ui::UiTextFieldWidget text;
            ui::UiButtonWidget    up, down, remove, conditions, actions;
        };

        const DialogueToolCatalog& catalog;
        DialogueRules              rules;
        DialogueStaging            staging;
        ui::UiButtonWidget         presentation;
        BitmapFont*                font  = nullptr;
        UiHandle                   panel = UI_INVALID_HANDLE;
        ui::UiLabelWidget          empty, heading, speakerTitle, textTitle, choicesTitle;
        ui::UiButtonWidget         duplicate, remove, start, end, entry, exit, addChoice;
        ui::UiTextFieldWidget      speaker, text;
        ui::UiScrollViewWidget     scroll;
        ui::UiStackWidget          stack;
        std::vector<ChoiceRow>     rows;
        std::string                selected, graphId;
        bool                       revealChoice = false;
    };
} // namespace gts::tools
