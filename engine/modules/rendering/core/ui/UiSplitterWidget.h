#pragma once

#include <chrono>
#include <optional>
#include <string>
#include "UiWidget.h"

namespace gts::ui
{
    struct UiSplitterDesc
    {
        UiDockEdge  edge;
        std::string accessibilityName;
        float       defaultPixels;
        UiColor     idleColor{.16f, .2f, .25f, 1};
        UiColor     focusColor{.32f, .72f, .95f, 1};
    };

    struct UiSplitterChange
    {
        float pixels;
        bool  finished;
    };

    class UiSplitterWidget final : public UiWidget
    {
        public:
        void                            build(UiWidgetContext& context, UiHandle parent, const UiSplitterDesc& desc);
        void                            sync(UiWidgetContext&    context,
                                             const UiLayoutSpec& layout,
                                             bool                visible,
                                             float               pixels,
                                             float               minimum,
                                             float               maximum);
        void                            onEvent(UiWidgetContext& context, UiEvent& event) override;
        std::optional<UiSplitterChange> consumeChange();

        private:
        UiSplitterDesc                        style{};
        UiHandle                              rule     = UI_INVALID_HANDLE;
        float                                 current  = 0;
        float                                 minimum  = 0;
        float                                 maximum  = 0;
        float                                 start    = 0;
        float                                 pointer  = 0;
        bool                                  dragging = false;
        bool                                  vertical = false;
        std::chrono::steady_clock::time_point lastClick{};
        std::optional<UiSplitterChange>       change;
    };
} // namespace gts::ui
