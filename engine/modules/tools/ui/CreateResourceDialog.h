#pragma once
#include "ToolPaneWidgets.h"
#include "UiDropdownWidget.h"
#include "UiInteraction.h"
#include <vector>

namespace gts::tools
{
    class CreateResourceDialog
    {
        public:
        void open(gts::ui::UiWidgetContext&,
                  BitmapFont*,
                  const std::string&                            folder,
                  bool                                          offerModel,
                  CreatePurpose                                 purpose,
                  const std::vector<gts::ui::UiDropdownOption>& pivots,
                  ResourceType                                  type);
        void sync(gts::ui::UiWidgetContext&);
        bool onEvent(gts::ui::UiWidgetContext&, UiEvent&, ToolCommandQueue&);
        void close(gts::ui::UiWidgetContext&);

        private:
        UiModalId                              modal   = UI_INVALID_MODAL;
        UiHandle                               overlay = UI_INVALID_HANDLE;
        ResourceTarget                         target;
        gts::ui::UiDropdownWidget              kind, folders, files;
        std::filesystem::path                  sourceFolder;
        std::vector<std::filesystem::path>     paths;
        std::vector<gts::ui::UiDropdownOption> sources;
        std::vector<gts::ui::UiDropdownOption> choices;
        gts::ui::UiTextFieldWidget             name;
        gts::ui::UiLabelWidget                 path;
        gts::ui::UiButtonWidget                accept, cancel, fromModel;
        std::vector<gts::ui::UiDropdownOption> pivots;
        uint32_t                               pivot    = 0;
        bool                                   useModel = false;
        bool                                   valid    = false;
    };
} // namespace gts::tools
