#pragma once

#include <cstddef>
#include <vector>
#include "ToolCommand.h"
#include "ToolPropertyTypes.h"
#include "UiIconWidget.h"
#include "UiWidget.h"

namespace gts::tools
{
    class ToolAnimationControls
    {
        public:
        ToolAnimationControls(gts::ui::UiWidgetContext& context, UiHandle parent, BitmapFont* font);
        void sync(gts::ui::UiWidgetContext& context, TimelinePlayback playback);
        void onEvent(gts::ui::UiWidgetContext& context,
                     UiEvent&                  event,
                     std::size_t               clipId,
                     float                     duration,
                     ToolCommandQueue&         commands);
        void destroy(gts::ui::UiWidgetContext& context);

        private:
        struct Button
        {
            gts::ui::UiButtonWidget widget;
            gts::ui::UiIconWidget   icon;
        };

        gts::ui::UiStackWidget row;
        std::vector<Button>    buttons;
        gts::ui::UiPanelWidget tooltip;
        gts::ui::UiLabelWidget caption;
    };
} // namespace gts::tools
