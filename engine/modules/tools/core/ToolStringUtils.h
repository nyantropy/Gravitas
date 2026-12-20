#pragma once
#include <cstddef>
#include <string>
namespace gts::tools::toolui
{
    std::string fileName(const std::string& path);
    std::string stemName(const std::string& path);
    std::string compact(const std::string& text, size_t maxChars);
    std::string fixed(float value, int precision = 2);
} // namespace gts::tools::toolui
