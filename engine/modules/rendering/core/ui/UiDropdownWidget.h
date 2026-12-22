#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "UiDisclosureButtonWidget.h"
#include "UiInteraction.h"
#include "UiNode.h"
#include "UiWidget.h"

namespace gts::ui
{
    struct UiDropdownOption
    {
        uint32_t    value = 0;
        std::string label;

        bool operator==(const UiDropdownOption&) const = default;
    };

    struct UiDropdownDesc
    {
        UiButtonDesc button;
        UiRectData   background{.color = {0.12f, 0.12f, 0.12f, 1.0f}, .cornerRadius = 5.0f, .usePixelMetrics = true};
        UiColor      hover{0.22f, 0.22f, 0.22f, 1.0f};
        UiColor      selected{0.1f, 0.35f, 0.55f, 1.0f};
        UiColor      focus{0.5f, 0.8f, 1.0f, 1.0f};
    };

    class UiDropdownWidget final : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, const UiDropdownDesc& desc);
        void sync(UiWidgetContext& context, const std::vector<UiDropdownOption>& options, uint32_t value);
        void onEvent(UiWidgetContext& context, UiEvent& event) override;
        std::optional<uint32_t> consumeSelection();
        void                    destroy(UiWidgetContext& context) override;

        private:
        void close(UiWidgetContext& context);

        UiDropdownDesc                style;
        UiDisclosureButtonWidget      trigger;
        std::vector<UiDropdownOption> options;
        uint32_t                      selected = 0;
        std::optional<uint32_t>       committed;
        UiHandle                      overlay = UI_INVALID_HANDLE;
        float                         popupWidth = 0.0f;
        UiHandle                      panel   = UI_INVALID_HANDLE;
        UiModalId                     modal   = UI_INVALID_MODAL;
        UiScrollViewWidget            scroll;
        std::vector<UiButtonWidget>   rows;
    };
} // namespace gts::ui
