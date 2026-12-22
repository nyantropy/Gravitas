#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "UiWidget.h"

namespace gts::ui
{
    class UiNumberFieldWidget final : public UiWidget
    {
        public:
        void build(UiWidgetContext& context, UiHandle parent, UiButtonDesc desc);
        void sync(UiWidgetContext& context, float value, float minimum, float maximum);
        void syncUnsigned(UiWidgetContext& context, uint32_t value, uint32_t minimum, uint32_t maximum);
        void onEvent(UiWidgetContext& context, UiEvent& event) override;
        void destroy(UiWidgetContext& context) override;

        bool                 editing() const;
        bool                 invalid() const;
        std::optional<float> consumeCommittedValue();
        std::optional<uint32_t> consumeCommittedUnsigned();

        private:
        void                    syncText(UiWidgetContext& context, std::string_view formatted);
        std::optional<float> parsedValue() const;
        std::optional<uint32_t> parsedUnsigned() const;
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
        bool                    unsignedMode = false;
        uint32_t                minimumUInt  = 0;
        uint32_t                maximumUInt  = 0;
        std::optional<uint32_t> committedUInt;
    };
} // namespace gts::ui
