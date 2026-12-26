#include "GtsJsonValue.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

GtsJsonValue::GtsJsonValue(bool data) : value(data) {}

GtsJsonValue::GtsJsonValue(double data) : value(data) {}

GtsJsonValue::GtsJsonValue(const char* data) : value(std::string(data)) {}

GtsJsonValue::GtsJsonValue(std::string data) : value(std::move(data)) {}

GtsJsonValue::GtsJsonValue(const glm::vec3& data) : value(Array{data.x, data.y, data.z}) {}

GtsJsonValue::GtsJsonValue(Array data) : value(std::move(data)) {}

GtsJsonValue::GtsJsonValue(Object data) : value(std::move(data)) {}

GtsJsonValue::Type GtsJsonValue::type() const
{
    return isNumber() ? Type::Number : static_cast<Type>(value.index());
}

bool GtsJsonValue::isNull() const
{
    return std::holds_alternative<std::monostate>(value);
}

bool GtsJsonValue::isBool() const
{
    return std::holds_alternative<bool>(value);
}

bool GtsJsonValue::isNumber() const
{
    return std::holds_alternative<double>(value) || isInteger() || isUnsignedInteger();
}

bool GtsJsonValue::isInteger() const
{
    return std::holds_alternative<int64_t>(value);
}

bool GtsJsonValue::isUnsignedInteger() const
{
    return std::holds_alternative<uint64_t>(value);
}

bool GtsJsonValue::isString() const
{
    return std::holds_alternative<std::string>(value);
}

bool GtsJsonValue::isArray() const
{
    return std::holds_alternative<Array>(value);
}

bool GtsJsonValue::isObject() const
{
    return std::holds_alternative<Object>(value);
}

bool GtsJsonValue::asBool() const
{
    return std::get<bool>(value);
}

double GtsJsonValue::asNumber() const
{
    if (isInteger())
        return static_cast<double>(asInteger());
    if (isUnsignedInteger())
        return static_cast<double>(asUnsignedInteger());
    return std::get<double>(value);
}

int64_t GtsJsonValue::asInteger() const
{
    return std::get<int64_t>(value);
}

uint64_t GtsJsonValue::asUnsignedInteger() const
{
    return std::get<uint64_t>(value);
}

const std::string& GtsJsonValue::asString() const
{
    return std::get<std::string>(value);
}

const GtsJsonValue::Array& GtsJsonValue::asArray() const
{
    return std::get<Array>(value);
}

const GtsJsonValue::Object& GtsJsonValue::asObject() const
{
    return std::get<Object>(value);
}

const GtsJsonValue* GtsJsonValue::find(std::string_view key) const
{
    const auto* object = tryObject();
    if (object == nullptr)
        return nullptr;
    for (const auto& [name, member] : *object)
        if (name == key)
            return &member;
    return nullptr;
}

const GtsJsonValue* GtsJsonValue::at(size_t index) const
{
    const auto* array = tryArray();
    return array != nullptr && index < array->size() ? &(*array)[index] : nullptr;
}

std::optional<bool> GtsJsonValue::tryBool() const
{
    if (!isBool())
        return std::nullopt;
    return asBool();
}

std::optional<std::string> GtsJsonValue::tryString() const
{
    if (!isString())
        return std::nullopt;
    return asString();
}

std::optional<double> GtsJsonValue::tryNumber() const
{
    if (!isNumber())
        return std::nullopt;
    const double number = asNumber();
    if (!std::isfinite(number))
        return std::nullopt;
    return number;
}

std::optional<int32_t> GtsJsonValue::tryInt32() const
{
    if (isInteger())
    {
        const int64_t number = asInteger();
        if (number < std::numeric_limits<int32_t>::min() || number > std::numeric_limits<int32_t>::max())
            return std::nullopt;
        return static_cast<int32_t>(number);
    }
    if (isUnsignedInteger())
    {
        const uint64_t number = asUnsignedInteger();
        if (number > static_cast<uint64_t>(std::numeric_limits<int32_t>::max()))
            return std::nullopt;
        return static_cast<int32_t>(number);
    }
    const auto number = tryNumber();
    if (!number || *number < std::numeric_limits<int32_t>::min() || *number > std::numeric_limits<int32_t>::max() ||
        std::trunc(*number) != *number)
        return std::nullopt;
    return static_cast<int32_t>(*number);
}

std::optional<uint32_t> GtsJsonValue::tryUInt32() const
{
    if (isInteger())
    {
        const int64_t number = asInteger();
        if (number < std::numeric_limits<uint32_t>::min() || number > std::numeric_limits<uint32_t>::max())
            return std::nullopt;
        return static_cast<uint32_t>(number);
    }
    if (isUnsignedInteger())
    {
        const uint64_t number = asUnsignedInteger();
        if (number > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max()))
            return std::nullopt;
        return static_cast<uint32_t>(number);
    }
    const auto number = tryNumber();
    if (!number || *number < std::numeric_limits<uint32_t>::min() || *number > std::numeric_limits<uint32_t>::max() ||
        std::trunc(*number) != *number)
        return std::nullopt;
    return static_cast<uint32_t>(*number);
}

std::optional<float> GtsJsonValue::tryFloat() const
{
    const auto number = tryNumber();
    if (!number || std::abs(*number) > std::numeric_limits<float>::max())
        return std::nullopt;
    return static_cast<float>(*number);
}

std::optional<uint64_t> GtsJsonValue::tryUInt64() const
{
    if (isUnsignedInteger())
        return asUnsignedInteger();
    if (isInteger())
    {
        const int64_t number = asInteger();
        if (number < 0)
            return std::nullopt;
        return static_cast<uint64_t>(number);
    }
    const auto number = tryNumber();
    if (!number || *number < 0 || *number >= 0x1p64 || std::trunc(*number) != *number)
        return std::nullopt;
    return static_cast<uint64_t>(*number);
}

std::optional<uint64_t> GtsJsonValue::findUInt64(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryUInt64();
}

const GtsJsonValue::Array* GtsJsonValue::tryArray() const
{
    return std::get_if<Array>(&value);
}

const GtsJsonValue::Object* GtsJsonValue::tryObject() const
{
    return std::get_if<Object>(&value);
}

std::optional<bool> GtsJsonValue::findBool(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryBool();
}

std::optional<std::string> GtsJsonValue::findString(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryString();
}

std::optional<double> GtsJsonValue::findNumber(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryNumber();
}

std::optional<int32_t> GtsJsonValue::findInt32(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryInt32();
}

std::optional<uint32_t> GtsJsonValue::findUInt32(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryUInt32();
}

std::optional<float> GtsJsonValue::findFloat(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? std::nullopt : member->tryFloat();
}

const GtsJsonValue::Array* GtsJsonValue::findArray(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? nullptr : member->tryArray();
}

const GtsJsonValue::Object* GtsJsonValue::findObject(std::string_view key) const
{
    const auto* member = find(key);
    return member == nullptr ? nullptr : member->tryObject();
}

namespace
{
    const GtsJsonValue* checkedMember(const GtsJsonValue& object, std::string_view key, bool required)
    {
        if (!object.isObject())
            throw std::invalid_argument("Expected an object when reading '" + std::string(key) + "'");
        const auto* member = object.find(key);
        if (!member && required)
            throw std::invalid_argument("Missing required field '" + std::string(key) + "'");
        return member;
    }

    const GtsJsonValue& checkedObject(const GtsJsonValue& object, std::string_view key, bool required)
    {
        static const GtsJsonValue empty{GtsJsonValue::Object{}};
        const auto*               member = checkedMember(object, key, required);
        if (!member)
            return empty;
        if (!member->isObject())
            throw std::invalid_argument("'" + std::string(key) + "' must be an object");
        return *member;
    }

    bool checkedBool(const GtsJsonValue& object, std::string_view key, std::optional<bool> fallback)
    {
        const auto* member = checkedMember(object, key, !fallback.has_value());
        if (!member)
            return *fallback;
        if (!member->isBool())
            throw std::invalid_argument("'" + std::string(key) + "' must be a boolean");
        return member->asBool();
    }

    template <typename T> T checkedNumber(std::string_view key, std::optional<T> number, GtsJsonRange<T> range)
    {
        if (!number || !std::isfinite(*number))
            throw std::invalid_argument("'" + std::string(key) + "' must be " +
                                        (std::is_integral_v<T> ? "an integer" : "a finite number"));
        if (!(range.minimum <= range.maximum))
            throw std::invalid_argument("Invalid range for '" + std::string(key) + "'");
        if (*number < range.minimum || *number > range.maximum)
            throw std::invalid_argument("'" + std::string(key) + "' must be between " + std::to_string(range.minimum) +
                                        " and " + std::to_string(range.maximum));
        return *number;
    }
} // namespace

void GtsJsonValue::set(std::string_view key, GtsJsonValue member)
{
    if (!isObject())
        throw std::invalid_argument("Expected an object when setting '" + std::string(key) + "'");
    auto& object = std::get<Object>(value);
    for (auto& [name, current] : object)
    {
        if (name == key)
        {
            current = std::move(member);
            return;
        }
    }
    object.emplace_back(std::string(key), std::move(member));
}

void GtsJsonValue::requireOnlyKeys(std::initializer_list<std::string_view> keys) const
{
    if (!isObject())
        throw std::invalid_argument("Expected an object");
    for (const auto& member : asObject())
        if (std::ranges::find(keys, member.first) == keys.end())
            throw std::invalid_argument("Unknown field '" + member.first + "'");
}

const GtsJsonValue& GtsJsonValue::requireObject(std::string_view key) const
{
    return checkedObject(*this, key, true);
}

const GtsJsonValue::Object& GtsJsonValue::objectOrEmpty(std::string_view key) const
{
    return checkedObject(*this, key, false).asObject();
}

const GtsJsonValue::Array& GtsJsonValue::requireArray(std::string_view key, size_t minimumSize) const
{
    const auto* values = checkedMember(*this, key, true)->tryArray();
    if (!values)
        throw std::invalid_argument("'" + std::string(key) + "' must be an array");
    if (minimumSize == 1 && values->empty())
        throw std::invalid_argument("'" + std::string(key) + "' must be a nonempty array");
    if (values->size() < minimumSize)
        throw std::invalid_argument("'" + std::string(key) + "' requires at least " + std::to_string(minimumSize) +
                                    " entries");
    return *values;
}

const std::string& GtsJsonValue::requireString(std::string_view key) const
{
    const auto& member = *checkedMember(*this, key, true);
    if (!member.isString())
        throw std::invalid_argument("'" + std::string(key) + "' must be a string");
    return member.asString();
}

const std::string& GtsJsonValue::requireNonBlankString(std::string_view key) const
{
    const auto& text = requireString(key);
    if (text.find_first_not_of(" \t\r\n") == std::string::npos)
        throw std::invalid_argument("'" + std::string(key) + "' must not be blank");
    return text;
}

int32_t GtsJsonValue::requireInt32(std::string_view key, GtsJsonRange<int32_t> range) const
{
    return checkedNumber(key, checkedMember(*this, key, true)->tryInt32(), range);
}

int32_t GtsJsonValue::int32Or(std::string_view key, int32_t fallback, GtsJsonRange<int32_t> range) const
{
    const auto* member = checkedMember(*this, key, false);
    return checkedNumber(key, member ? member->tryInt32() : std::optional{fallback}, range);
}

glm::vec3 GtsJsonValue::requireVec3(std::string_view key) const
{
    const auto& items = requireArray(key);
    if (items.size() != 3)
        throw std::invalid_argument("'" + std::string(key) + "' requires exactly three numbers");
    glm::vec3 result;
    for (int i = 0; i < 3; ++i)
        result[i] = checkedNumber(key, items[i].tryFloat(), {});
    return result;
}

float GtsJsonValue::requireFloat(std::string_view key, GtsJsonRange<float> range) const
{
    return checkedNumber(key, checkedMember(*this, key, true)->tryFloat(), range);
}

float GtsJsonValue::floatOr(std::string_view key, float fallback, GtsJsonRange<float> range) const
{
    const auto* member = checkedMember(*this, key, false);
    return checkedNumber(key, member ? member->tryFloat() : std::optional{fallback}, range);
}

bool GtsJsonValue::requireBool(std::string_view key) const
{
    return checkedBool(*this, key, std::nullopt);
}

bool GtsJsonValue::boolOr(std::string_view key, bool fallback) const
{
    return checkedBool(*this, key, fallback);
}
