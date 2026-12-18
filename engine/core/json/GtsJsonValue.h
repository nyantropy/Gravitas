#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

struct GtsJsonValue
{
    using Array  = std::vector<GtsJsonValue>;
    using Object = std::vector<std::pair<std::string, GtsJsonValue>>;
    enum class Type
    {
        Null,
        Bool,
        Number,
        String,
        Array,
        Object
    };

    std::variant<std::monostate, bool, double, std::string, Array, Object, int64_t, uint64_t> value;

    GtsJsonValue() = default;
    GtsJsonValue(bool data);
    GtsJsonValue(double data);
    template <std::signed_integral T> GtsJsonValue(T data) : value(static_cast<int64_t>(data)) {}
    template <std::unsigned_integral T> GtsJsonValue(T data) : value(static_cast<uint64_t>(data)) {}
    GtsJsonValue(const char* data);
    GtsJsonValue(std::string data);
    GtsJsonValue(Array data);
    GtsJsonValue(Object data);

    Type type() const;
    bool isNull() const;
    bool isBool() const;
    bool isNumber() const;
    bool isInteger() const;
    bool isUnsignedInteger() const;
    bool isString() const;
    bool isArray() const;
    bool isObject() const;

    bool                       asBool() const;
    double                     asNumber() const;
    int64_t                    asInteger() const;
    uint64_t                   asUnsignedInteger() const;
    const std::string&         asString() const;
    const Array&               asArray() const;
    const Object&              asObject() const;
    const GtsJsonValue*        find(std::string_view key) const;
    std::optional<bool>        tryBool() const;
    std::optional<bool>        findBool(std::string_view key) const;
    std::optional<std::string> tryString() const;
    std::optional<std::string> findString(std::string_view key) const;
    std::optional<double>      tryNumber() const;
    std::optional<double>      findNumber(std::string_view key) const;
    std::optional<int32_t>     tryInt32() const;
    std::optional<int32_t>     findInt32(std::string_view key) const;
    std::optional<uint32_t>    tryUInt32() const;
    std::optional<uint32_t>    findUInt32(std::string_view key) const;
    std::optional<uint64_t>    tryUInt64() const;
    std::optional<uint64_t>    findUInt64(std::string_view key) const;
    std::optional<float>       tryFloat() const;
    std::optional<float>       findFloat(std::string_view key) const;
    const Array*               tryArray() const;
    const Object*              tryObject() const;
    const Array*               findArray(std::string_view key) const;
    const Object*              findObject(std::string_view key) const;
    const GtsJsonValue*        at(size_t index) const;
};
