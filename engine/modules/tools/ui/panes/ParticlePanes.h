#pragma once

#include <array>
#include <string>
#include "ToolPaneBase.h"
#include "UiInteraction.h"
#include "UiTextFieldWidget.h"

namespace gts::tools
{
    class EffectHierarchyPane final : public ToolPaneBase
    {
        public:
        EffectHierarchyPane();

        void build(gts::ui::UiWidgetContext& context,
                   UiHandle                  parent,
                   BitmapFont*               font,
                   const UiLayoutSpec&       layout) override;

        void update(gts::ui::UiWidgetContext& context,
                    const ToolShellView&      view,
                    const UiLayoutSpec&       layout,
                    bool                      visible) override;

        void onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     ToolCommandQueue&         commands,
                     const ToolShellView&      view) override;

        void destroy(gts::ui::UiWidgetContext& context) override;

        private:
        ToolListSection effects;
        ToolListSection emitters;
        std::array<gts::ui::UiButtonWidget, 6> actions;

        void closeDialog(gts::ui::UiWidgetContext& context);

        UiModalId                  modal   = UI_INVALID_MODAL;
        UiHandle                   overlay = UI_INVALID_HANDLE;
        ToolCommand                pending;
        std::string                confirmText;
        gts::ui::UiTextFieldWidget name;
        gts::ui::UiButtonWidget    confirm;
        gts::ui::UiButtonWidget    cancel;
    };
} // namespace gts::tools
