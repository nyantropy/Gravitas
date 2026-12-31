#pragma once

#include <string>
#include "ToolCommand.h"
#include "UiInteraction.h"
#include "UiTextFieldWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
    struct ToolCommandDialogDesc
    {
        std::string title;
        std::string prompt;
        std::string field;
        std::string confirm;
        bool        offerSave = false;
    };

    class ToolCommandDialog
    {
        public:
        void open(gts::ui::UiWidgetContext&    context,
                  BitmapFont*                  font,
                  ToolCommand                  command,
                  const ToolCommandDialogDesc& desc);
        void sync(gts::ui::UiWidgetContext& context);
        bool onEvent(gts::ui::UiWidgetContext& context, UiEvent& event, ToolCommandQueue& commands);
        void close(gts::ui::UiWidgetContext& context);

        private:
        bool canConfirm() const;

        UiModalId                  modal   = UI_INVALID_MODAL;
        UiHandle                   overlay = UI_INVALID_HANDLE;
        ToolCommand                pending;
        std::string                confirmText;
        gts::ui::UiTextFieldWidget name;
        gts::ui::UiButtonWidget    confirm;
        gts::ui::UiButtonWidget    cancel;
        gts::ui::UiButtonWidget    save;
    };
} // namespace gts::tools
