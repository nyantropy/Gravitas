#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "UiTextFieldWidget.h"

namespace gts::ui
{
    class UiNumberFieldWidget final : public UiTextFieldWidget
    {
        public:
        void sync(UiWidgetContext& context, float value, float minimum, float maximum);
        void syncUnsigned(UiWidgetContext& context, uint32_t value, uint32_t minimum, uint32_t maximum);
        void destroy(UiWidgetContext& context) override;

        bool                    invalid() const;
        std::optional<float>    consumeCommittedValue();
        std::optional<uint32_t> consumeCommittedUnsigned();

        private:
        bool                    prepareInsertion(std::string& insertion) const override;
        bool                    submit() override;
        std::optional<float>    parsedValue() const;
        std::optional<uint32_t> parsedUnsigned() const;

        float                   minimum = 0;
        float                   maximum = 0;
        std::optional<float>    committed;
        bool                    unsignedMode = false;
        uint32_t                minimumUInt  = 0;
        uint32_t                maximumUInt  = 0;
        std::optional<uint32_t> committedUInt;
    };
} // namespace gts::ui
