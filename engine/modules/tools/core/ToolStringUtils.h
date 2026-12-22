#pragma once
#include <cstddef>
#include <string>
#include <string_view>
namespace gts::tools::toolui
{
    bool        matchesSearch(std::string_view text, std::string_view query);
    std::string fileName(const std::string& path);
    std::string stemName(const std::string& path);
    std::string compact(const std::string& text, size_t maxChars);
    std::string fixed(float value, int precision = 2);
} // namespace gts::tools::toolui
