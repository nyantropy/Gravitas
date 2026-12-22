#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "UiWidget.h"

namespace gts::ui
{
    class UiNumberFieldWidget final : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc);
        void sync(UiWidgetContext& context, float value, float minimum, float maximum);
        void onEvent(UiWidgetContext& context, UiEvent& event) override;
        void destroy(UiWidgetContext& context) override;

        bool                 editing() const;
        bool                 invalid() const;
        std::optional<float> consumeCommittedValue();

        private:
        std::optional<float> parsedValue() const;
        float                advance(const UiWidgetContext& context, size_t count) const;

        UiButtonWidget       control;
        UiHandle             marker = UI_INVALID_HANDLE;
        const BitmapFont*    font   = nullptr;
        std::string          text;
        size_t               anchor  = 0;
        size_t               caret   = 0;
        float                minimum = 0;
        float                maximum = 0;
        bool                 active  = false;
        std::optional<float> committed;
    };
} // namespace gts::ui
