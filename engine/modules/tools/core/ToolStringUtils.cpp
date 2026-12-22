#include "ToolStringUtils.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace gts::tools::toolui
{
    bool matchesSearch(std::string_view text, std::string_view query)
    {
        return query.empty() || std::search(text.begin(),
                                            text.end(),
                                            query.begin(),
                                            query.end(),
                                            [](unsigned char a, unsigned char b)
                                            {
                                                return std::tolower(a) == std::tolower(b);
                                            }) != text.end();
    }

    std::string fileName(const std::string& path)
    {
        if (path.empty())
            return {};

        std::filesystem::path fsPath(path);
        const std::string     name = fsPath.filename().string();
        return name.empty() ? path : name;
    }

    std::string stemName(const std::string& path)
    {
        if (path.empty())
            return {};

        std::filesystem::path fsPath(path);
        const std::string     name = fsPath.stem().string();
        return name.empty() ? fileName(path) : name;
    }

    std::string compact(const std::string& text, size_t maxChars)
    {
        if (text.size() <= maxChars || maxChars < 8)
            return text;

        const size_t left  = (maxChars - 3) / 2;
        const size_t right = maxChars - 3 - left;
        return text.substr(0, left) + "..." + text.substr(text.size() - right);
    }

    std::string fixed(float value, int precision)
    {
        std::ostringstream out;
        out << std::fixed << std::setprecision(precision) << value;
        return out.str();
    }
} // namespace gts::tools::toolui
