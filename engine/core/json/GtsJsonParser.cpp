#include "GtsJsonParser.h"

#include <array>
#include <charconv>
#include <fstream>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <system_error>
#include <unordered_set>
#include <utility>

namespace
{
    constexpr size_t maxDepth = 128;

    bool readUtf8(std::string_view source, size_t& position, uint32_t& codepoint)
    {
        if (position == source.size())
            return false;
        const auto first = static_cast<unsigned char>(source[position++]);
        if (first < 0x80)
        {
            codepoint = first;
            return true;
        }
        unsigned remaining = 0;
        uint32_t minimum   = 0;
        if (first >= 0xc2 && first <= 0xdf)
        {
            codepoint = first & 0x1f;
            remaining = 1;
            minimum   = 0x80;
        }
        else if (first >= 0xe0 && first <= 0xef)
        {
            codepoint = first & 0x0f;
            remaining = 2;
            minimum   = 0x800;
        }
        else if (first >= 0xf0 && first <= 0xf4)
        {
            codepoint = first & 0x07;
            remaining = 3;
            minimum   = 0x10000;
        }
        else
            return false;
        while (remaining-- != 0)
        {
            if (position == source.size())
                return false;
            const auto byte = static_cast<unsigned char>(source[position++]);
            if ((byte & 0xc0) != 0x80)
                return false;
            codepoint = (codepoint << 6) | (byte & 0x3f);
        }
        return codepoint >= minimum && codepoint <= 0x10ffff && !(codepoint >= 0xd800 && codepoint <= 0xdfff);
    }

    class JsonReader
    {
        public:
        explicit JsonReader(std::string_view source) : source(source) {}

        bool parse(GtsJsonValue& output, std::string* error)
        {
            GtsJsonValue parsed;
            bool         valid = readValue(parsed, 0);
            skipWhitespace();
            if (valid && position != source.size())
                valid = reportError("Unexpected trailing content");
            if (error != nullptr)
                *error = valid ? "" : message + " at byte " + std::to_string(position);
            if (valid)
                output = std::move(parsed);
            return valid;
        }

        private:
        std::string_view source;
        size_t           position = 0;
        std::string      message;

        bool reportError(const char* reason)
        {
            message = reason;
            return false;
        }

        void skipWhitespace()
        {
            while (position < source.size() && (source[position] == ' ' || source[position] == '\t' ||
                                                source[position] == '\n' || source[position] == '\r'))
                ++position;
        }

        bool consumeCharacter(char ch)
        {
            if (position < source.size() && source[position] == ch)
            {
                ++position;
                return true;
            }
            return false;
        }

        bool nextCharacterIsDigit() const
        {
            return position < source.size() && source[position] >= '0' && source[position] <= '9';
        }

        bool readUnicodeEscape(uint32_t& value)
        {
            value = 0;
            for (unsigned i = 0; i < 4; ++i)
            {
                if (position == source.size())
                    return reportError("Incomplete Unicode escape");
                const char ch = source[position++];
                unsigned   digit;
                if (ch >= '0' && ch <= '9')
                    digit = ch - '0';
                else if (ch >= 'a' && ch <= 'f')
                    digit = ch - 'a' + 10;
                else if (ch >= 'A' && ch <= 'F')
                    digit = ch - 'A' + 10;
                else
                    return reportError("Invalid Unicode escape");
                value = (value << 4) | digit;
            }
            return true;
        }

        bool readString(std::string& output)
        {
            if (!consumeCharacter('"'))
                return reportError("Expected a string");
            while (position < source.size())
            {
                const auto ch = static_cast<unsigned char>(source[position++]);
                if (ch == '"')
                    return true;
                if (ch < 0x20)
                    return reportError("Unescaped control character");
                if (ch >= 0x80)
                {
                    const size_t begin = --position;
                    uint32_t     codepoint;
                    if (!readUtf8(source, position, codepoint))
                        return reportError("Invalid UTF-8");
                    output.append(source.substr(begin, position - begin));
                    continue;
                }
                if (ch != '\\')
                {
                    output.push_back(static_cast<char>(ch));
                    continue;
                }
                if (position == source.size())
                    return reportError("Incomplete escape");
                switch (source[position++])
                {
                case '"':
                    output.push_back('"');
                    break;
                case '\\':
                    output.push_back('\\');
                    break;
                case '/':
                    output.push_back('/');
                    break;
                case 'b':
                    output.push_back('\b');
                    break;
                case 'f':
                    output.push_back('\f');
                    break;
                case 'n':
                    output.push_back('\n');
                    break;
                case 'r':
                    output.push_back('\r');
                    break;
                case 't':
                    output.push_back('\t');
                    break;
                case 'u':
                {
                    uint32_t codepoint;
                    if (!readUnicodeEscape(codepoint))
                        return false;
                    if (codepoint >= 0xd800 && codepoint <= 0xdbff)
                    {
                        if (!consumeCharacter('\\') || !consumeCharacter('u'))
                            return reportError("Missing low surrogate");
                        uint32_t low;
                        if (!readUnicodeEscape(low))
                            return false;
                        if (low < 0xdc00 || low > 0xdfff)
                            return reportError("Invalid low surrogate");
                        codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + low - 0xdc00;
                    }
                    else if (codepoint >= 0xdc00 && codepoint <= 0xdfff)
                        return reportError("Unpaired low surrogate");
                    if (codepoint <= 0x7f)
                        output.push_back(static_cast<char>(codepoint));
                    else if (codepoint <= 0x7ff)
                    {
                        output.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
                        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
                    }
                    else if (codepoint <= 0xffff)
                    {
                        output.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
                        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
                        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
                    }
                    else
                    {
                        output.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
                        output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
                        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
                        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
                    }
                    break;
                }
                default:
                    return reportError("Invalid escape");
                }
            }
            return reportError("Unterminated string");
        }

        bool readValue(GtsJsonValue& output, size_t depth)
        {
            skipWhitespace();
            if (position == source.size())
                return reportError("Unexpected end of JSON");
            if (depth > maxDepth)
                return reportError("Nesting limit exceeded");
            if (consumeCharacter('{'))
            {
                GtsJsonValue::Object            object;
                std::unordered_set<std::string> keys;
                skipWhitespace();
                if (!consumeCharacter('}'))
                {
                    do
                    {
                        skipWhitespace();
                        std::string key;
                        if (!readString(key))
                            return false;
                        if (!keys.insert(key).second)
                            return reportError("Duplicate object key");
                        skipWhitespace();
                        if (!consumeCharacter(':'))
                            return reportError("Expected ':'");
                        GtsJsonValue member;
                        if (!readValue(member, depth + 1))
                            return false;
                        object.emplace_back(std::move(key), std::move(member));
                        skipWhitespace();
                        if (consumeCharacter('}'))
                        {
                            output.value = std::move(object);
                            return true;
                        }
                    } while (consumeCharacter(','));
                    return reportError("Expected ',' or '}'");
                }
                output.value = std::move(object);
                return true;
            }
            if (consumeCharacter('['))
            {
                GtsJsonValue::Array array;
                skipWhitespace();
                if (!consumeCharacter(']'))
                {
                    do
                    {
                        GtsJsonValue item;
                        if (!readValue(item, depth + 1))
                            return false;
                        array.push_back(std::move(item));
                        skipWhitespace();
                        if (consumeCharacter(']'))
                        {
                            output.value = std::move(array);
                            return true;
                        }
                    } while (consumeCharacter(','));
                    return reportError("Expected ',' or ']'");
                }
                output.value = std::move(array);
                return true;
            }
            if (source[position] == '"')
            {
                std::string string;
                if (!readString(string))
                    return false;
                output.value = std::move(string);
                return true;
            }
            for (const auto literal : {"true", "false", "null"})
            {
                const std::string_view token(literal);
                if (source.substr(position, token.size()) == token)
                {
                    position += token.size();
                    if (token != "null")
                        output.value = token == "true";
                    return true;
                }
            }
            if (source[position] != '-' && !nextCharacterIsDigit())
                return reportError("Unexpected token");

            const size_t begin = position;
            consumeCharacter('-');
            if (!consumeCharacter('0'))
            {
                if (!nextCharacterIsDigit())
                    return reportError("Expected a digit");
                while (nextCharacterIsDigit())
                    ++position;
            }
            if (consumeCharacter('.'))
            {
                if (!nextCharacterIsDigit())
                    return reportError("Expected fractional digits");
                while (nextCharacterIsDigit())
                    ++position;
            }
            if (consumeCharacter('e') || consumeCharacter('E'))
            {
                if (!consumeCharacter('+'))
                    consumeCharacter('-');
                if (!nextCharacterIsDigit())
                    return reportError("Expected exponent digits");
                while (nextCharacterIsDigit())
                    ++position;
            }
            const auto token = source.substr(begin, position - begin);
            if (token.find_first_of(".eE") == std::string_view::npos && token != "-0")
            {
                if (token.front() == '-')
                {
                    int64_t    number;
                    const auto result = std::from_chars(token.data(), token.data() + token.size(), number);
                    if (result.ec != std::errc{})
                        return reportError("Integer is out of range");
                    output.value = number;
                }
                else
                {
                    uint64_t   number;
                    const auto result = std::from_chars(token.data(), token.data() + token.size(), number);
                    if (result.ec != std::errc{})
                        return reportError("Integer is out of range");
                    output.value = number;
                }
                return true;
            }
            double     number;
            const auto result = std::from_chars(source.data() + begin, source.data() + position, number);
            if (result.ec != std::errc{} || result.ptr != source.data() + position || !std::isfinite(number))
                return reportError("Number is out of range");
            output.value = number;
            return true;
        }
    };

    void writeString(std::string& output, std::string_view string)
    {
        output.push_back('"');
        constexpr char hex[] = "0123456789abcdef";
        for (size_t i = 0; i < string.size();)
        {
            const size_t begin = i;
            uint32_t     codepoint;
            if (!readUtf8(string, i, codepoint))
                throw std::invalid_argument("Cannot serialize invalid UTF-8");
            if (codepoint == '"' || codepoint == '\\')
            {
                output.push_back('\\');
                output.push_back(static_cast<char>(codepoint));
            }
            else if (codepoint < 0x20)
            {
                output += "\\u00";
                output.push_back(hex[codepoint >> 4]);
                output.push_back(hex[codepoint & 15]);
            }
            else
                output.append(string.substr(begin, i - begin));
        }
        output.push_back('"');
    }

    void writeValue(std::string& output, const GtsJsonValue& value, int indent, size_t depth)
    {
        if (depth > maxDepth)
            throw std::invalid_argument("JSON nesting limit exceeded");
        if (value.isNull())
        {
            output += "null";
            return;
        }
        if (value.isBool())
        {
            output += value.asBool() ? "true" : "false";
            return;
        }
        if (value.isString())
        {
            writeString(output, value.asString());
            return;
        }
        if (value.isNumber())
        {
            const double number = value.asNumber();
            if (!std::isfinite(number))
                throw std::invalid_argument("Cannot serialize a non-finite JSON number");
            char                 buffer[64];
            std::to_chars_result result;
            if (value.isInteger())
                result = std::to_chars(buffer, buffer + sizeof(buffer), value.asInteger());
            else if (value.isUnsignedInteger())
                result = std::to_chars(buffer, buffer + sizeof(buffer), value.asUnsignedInteger());
            else
                result = std::to_chars(buffer, buffer + sizeof(buffer), number);
            if (result.ec != std::errc{})
                throw std::invalid_argument("Cannot serialize JSON number");
            output.append(buffer, result.ptr);
            return;
        }
        const bool   object = value.isObject();
        const size_t size   = object ? value.asObject().size() : value.asArray().size();
        output.push_back(object ? '{' : '[');
        std::unordered_set<std::string_view> keys;
        for (size_t i = 0; i < size; ++i)
        {
            output += i == 0 ? "\n" : ",\n";
            output.append(static_cast<size_t>(indent + 2), ' ');
            if (object)
            {
                const auto& [key, member] = value.asObject()[i];
                if (!keys.insert(key).second)
                    throw std::invalid_argument("Cannot serialize duplicate JSON keys");
                writeString(output, key);
                output += ": ";
                writeValue(output, member, indent + 2, depth + 1);
            }
            else
                writeValue(output, value.asArray()[i], indent + 2, depth + 1);
        }
        if (size != 0)
        {
            output += '\n';
            output.append(static_cast<size_t>(indent), ' ');
        }
        output.push_back(object ? '}' : ']');
    }
} // namespace

bool GtsJsonParser::parse(std::string_view source, GtsJsonValue& output, std::string* error)
{
    return JsonReader(source).parse(output, error);
}

std::string GtsJsonParser::serialize(const GtsJsonValue& value, int indent)
{
    if (indent < 0 || indent > 256)
        throw std::invalid_argument("JSON indentation is out of range");
    std::string output;
    writeValue(output, value, indent, 0);
    return output;
}

GtsJsonFileError::GtsJsonFileError(const std::filesystem::path& path, const std::string& action)
    : std::runtime_error("Could not " + action + " JSON file '" + path.string() + "'"), operation(action)
{
}

GtsJsonValue GtsJsonParser::loadFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw GtsJsonFileError(path, "open");

    std::string            source;
    std::array<char, 8192> buffer;
    while (input.read(buffer.data(), buffer.size()))
        source.append(buffer.data(), buffer.size());
    if (input.bad() || !input.eof())
        throw GtsJsonFileError(path, "read");
    source.append(buffer.data(), static_cast<size_t>(input.gcount()));
    input.clear();
    input.close();
    if (input.fail())
        throw GtsJsonFileError(path, "close");

    GtsJsonValue document;
    std::string  error;
    if (!parse(source, document, &error))
        throw std::invalid_argument(error);
    return document;
}

void GtsJsonParser::saveFile(const std::filesystem::path& path, const GtsJsonValue& value)
{
    const auto    json = serialize(value);
    std::ofstream output(path, std::ios::trunc);
    if (!output)
        throw GtsJsonFileError(path, "open");
    if (!(output << json << '\n'))
        throw GtsJsonFileError(path, "write");
    output.close();
    if (output.fail())
        throw GtsJsonFileError(path, "close");
}

void GtsJsonParser::replaceFile(const std::filesystem::path& path, const GtsJsonValue& value)
{
    auto temporary = path;
    temporary += ".tmp";
    if (std::filesystem::symlink_status(temporary).type() != std::filesystem::file_type::not_found)
        throw std::runtime_error("JSON temporary file already exists: " + temporary.string());

    try
    {
        saveFile(temporary, value);
        std::filesystem::rename(temporary, path);
    }
    catch (...)
    {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
}
