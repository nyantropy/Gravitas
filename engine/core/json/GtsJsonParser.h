#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

#include "GtsJsonValue.h"

class GtsJsonFileError : public std::runtime_error
{
    public:
    GtsJsonFileError(const std::filesystem::path& path, const std::string& operation);
    const std::string operation;
};

class GtsJsonParser
{
    public:
    static GtsJsonValue loadFile(const std::filesystem::path& path);
    static void         saveFile(const std::filesystem::path& path, const GtsJsonValue& value);
    static void         replaceFile(const std::filesystem::path& path, const GtsJsonValue& value);
    static bool         parse(std::string_view source, GtsJsonValue& output, std::string* error = nullptr);
    static std::string  serialize(const GtsJsonValue& value, int indent = 0);
};
