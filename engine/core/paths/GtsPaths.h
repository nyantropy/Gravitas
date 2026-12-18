#pragma once

#include <filesystem>

class GtsPaths
{
    public:
    static void                         setProjectRoot(const std::filesystem::path& root);
    static const std::filesystem::path& getProjectRoot();
};
