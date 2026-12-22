#include "UiNumberFieldWidget.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace gts::ui
{
    void UiNumberFieldWidget::sync(UiWidgetContext& context, float value, float minValue, float maxValue)
    {
        unsignedMode = false;
        minimum      = minValue;
        maximum      = maxValue;
        char       buffer[64];
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
        UiTextFieldWidget::sync(context, {buffer, static_cast<size_t>(result.ptr - buffer)});
    }

    void
    UiNumberFieldWidget::syncUnsigned(UiWidgetContext& context, uint32_t value, uint32_t minValue, uint32_t maxValue)
    {
        unsignedMode = true;
        minimumUInt  = minValue;
        maximumUInt  = maxValue;
        UiTextFieldWidget::sync(context, std::to_string(value));
    }

    bool UiNumberFieldWidget::prepareInsertion(std::string& insertion) const
    {
        if (insertion.find_first_not_of("0123456789.,-") != std::string::npos)
            return false;
        std::ranges::replace(insertion, ',', '.');
        return true;
    }

    bool UiNumberFieldWidget::submit()
    {
        if (unsignedMode)
        {
            committedUInt = parsedUnsigned();
            return committedUInt.has_value();
        }
        committed = parsedValue();
        return committed.has_value();
    }

    std::optional<float> UiNumberFieldWidget::parsedValue() const
    {
        float      value  = 0;
        const auto end    = text().data() + text().size();
        const auto result = std::from_chars(text().data(), end, value, std::chars_format::fixed);
        if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value) || value < minimum ||
            value > maximum)
            return std::nullopt;
        return value;
    }

    std::optional<uint32_t> UiNumberFieldWidget::parsedUnsigned() const
    {
        uint32_t   value  = 0;
        const auto end    = text().data() + text().size();
        const auto result = std::from_chars(text().data(), end, value);
        if (result.ec != std::errc{} || result.ptr != end || value < minimumUInt || value > maximumUInt)
            return std::nullopt;
        return value;
    }

    bool UiNumberFieldWidget::invalid() const
    {
        return editing() && (unsignedMode ? !parsedUnsigned() : !parsedValue());
    }

    std::optional<float> UiNumberFieldWidget::consumeCommittedValue()
    {
        return std::exchange(committed, std::nullopt);
    }

    std::optional<uint32_t> UiNumberFieldWidget::consumeCommittedUnsigned()
    {
        return std::exchange(committedUInt, std::nullopt);
    }

    void UiNumberFieldWidget::destroy(UiWidgetContext& context)
    {
        UiTextFieldWidget::destroy(context);
        committed.reset();
        committedUInt.reset();
    }
} // namespace gts::ui
