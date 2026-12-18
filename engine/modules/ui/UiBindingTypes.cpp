#include "UiBindingTypes.h"

#include <cmath>
#include <cstdlib>
#include <sstream>
#include <utility>

#include "UiNodeQueries.h"

bool UiBindingFrameResult::changed() const
{
    return applied > 0 || removed > 0;
}

UiBindingSource
makeBindingSource(std::function<UiBindingValue()> read, std::function<uint64_t()> revision, std::function<bool()> alive)
{
    UiBindingSource source;
    source.read     = std::move(read);
    source.revision = std::move(revision);
    source.alive    = std::move(alive);
    return source;
}

bool uiBindingValueAsBool(const UiBindingValue& value, bool& outValue)
{
    if (const auto* typed = std::get_if<bool>(&value))
    {
        outValue = *typed;
        return true;
    }
    if (const auto* typed = std::get_if<int64_t>(&value))
    {
        outValue = *typed != 0;
        return true;
    }
    if (const auto* typed = std::get_if<double>(&value))
    {
        outValue = std::fabs(*typed) > 0.000001;
        return true;
    }
    if (const auto* typed = std::get_if<std::string>(&value))
    {
        outValue = !typed->empty();
        return true;
    }
    return false;
}

bool uiBindingValueAsFloat(const UiBindingValue& value, float& outValue)
{
    if (const auto* typed = std::get_if<bool>(&value))
    {
        outValue = *typed ? 1.0f : 0.0f;
        return true;
    }
    if (const auto* typed = std::get_if<int64_t>(&value))
    {
        outValue = static_cast<float>(*typed);
        return true;
    }
    if (const auto* typed = std::get_if<double>(&value))
    {
        outValue = static_cast<float>(*typed);
        return true;
    }
    if (const auto* typed = std::get_if<std::string>(&value))
    {
        char*       end    = nullptr;
        const float parsed = std::strtof(typed->c_str(), &end);
        if (end != typed->c_str())
        {
            outValue = parsed;
            return true;
        }
    }
    return false;
}

bool uiBindingValueAsString(const UiBindingValue& value, std::string& outValue)
{
    outValue = uiBindingValueToString(value);
    return true;
}

bool uiBindingValueAsColor(const UiBindingValue& value, UiColor& outValue)
{
    if (const auto* typed = std::get_if<UiColor>(&value))
    {
        outValue = *typed;
        return true;
    }
    return false;
}

bool uiBindingValueAsVec2(const UiBindingValue& value, UiVec2& outValue)
{
    if (const auto* typed = std::get_if<UiVec2>(&value))
    {
        outValue = *typed;
        return true;
    }
    return false;
}

std::string uiBindingValueToString(const UiBindingValue& value)
{
    if (std::holds_alternative<std::monostate>(value))
        return {};
    if (const auto* typed = std::get_if<bool>(&value))
        return *typed ? "true" : "false";
    if (const auto* typed = std::get_if<int64_t>(&value))
        return std::to_string(*typed);
    if (const auto* typed = std::get_if<double>(&value))
    {
        std::ostringstream out;
        out << *typed;
        return out.str();
    }
    if (const auto* typed = std::get_if<std::string>(&value))
        return *typed;
    if (const auto* typed = std::get_if<UiNodePayload>(&value))
        return gts::ui::detail::uiPayloadText(*typed);
    return {};
}
