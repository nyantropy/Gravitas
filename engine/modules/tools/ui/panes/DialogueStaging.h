#pragma once

#include <vector>

#include "DialogueEditorSession.h"
#include "UiDropdownWidget.h"
#include "UiNumberFieldWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
    class DialogueStaging
    {
        public:
        void open(ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font, const DialogueToolCatalog& catalog);
        void sync(ui::UiWidgetContext& context, const DialogueDraft& draft);
        bool edit(ui::UiWidgetContext& context, UiEvent& event, DialogueDraft& draft);
        void close(ui::UiWidgetContext& context);
        bool active() const;

        private:
        ui::UiScrollViewWidget            scroll;
        ui::UiStackWidget                 stack;
        ui::UiLabelWidget                 title, hint, stageTitle, cueTitle;
        ui::UiButtonWidget                back, copyStage, removeStage, add, remove;
        ui::UiDropdownWidget              mode, overrideMode, stage, background, character, image, target;
        ui::UiNumberFieldWidget           x, y, width, height, fade, appear, shake, amplitude, frequency;
        std::vector<UiHandle>             interactiveRows, stageRows, characterRows;
        std::vector<std::string>          imageIds;
        std::vector<ui::UiDropdownOption> images, backgrounds;
        std::size_t                       selected = 0;
    };
} // namespace gts::tools
