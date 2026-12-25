#pragma once

#include <optional>
#include <string>

#include "UiWidget.h"

namespace gts::ui
{
    float stepValue(float value, float step, float stepCount);

    struct UiSliderDesc
    {
        UiLayoutSpec layout;
        std::string  accessibilityName;
        UiColor      trackColor{0.12f, 0.12f, 0.12f, 1.0f};
        UiColor      fillColor{0.2f, 0.6f, 1.0f, 1.0f};
        UiColor      thumbColor{};
        UiColor      focusColor{0.5f, 0.8f, 1.0f, 1.0f};
        // Report drag samples as they change and restore the starting value on cancel.
        bool liveUpdate = false;
    };

    class UiSliderWidget final : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiSliderDesc& desc);
        // Returns the displayed value, including any uncommitted drag.
        float                sync(UiWidgetContext& context, float value, float minimum, float maximum, float step);
        void                 onEvent(UiWidgetContext& context, UiEvent& event) override;
        std::optional<float> consumeCommittedValue();
        void                 destroy(UiWidgetContext& context) override;

        private:
        UiSliderDesc         style;
        UiHandle             track          = UI_INVALID_HANDLE;
        UiHandle             fill           = UI_INVALID_HANDLE;
        UiHandle             thumb          = UI_INVALID_HANDLE;
        float                minimum        = 0.0f;
        float                maximum        = 1.0f;
        float                step           = 0.0f;
        float                current        = 0.0f;
        float                dragStartValue = 0.0f;
        std::optional<float> thumbPressX;
        std::optional<float> draft;
        std::optional<float> committed;
    };
} // namespace gts::ui
