#include "GtsPaths.h"

#include <optional>

#include "EnginePaths.h"

namespace
{
    std::optional<std::filesystem::path> projectRoot;
}

void GtsPaths::setProjectRoot(const std::filesystem::path& root)
{
    projectRoot = root.lexically_normal();
}

const std::filesystem::path& GtsPaths::getProjectRoot()
{
    if (projectRoot)
        return *projectRoot;

    static const std::filesystem::path fallbackRoot =
        std::filesystem::path(EnginePaths::ENGINE_ROOT).lexically_normal();
    return fallbackRoot;
}
