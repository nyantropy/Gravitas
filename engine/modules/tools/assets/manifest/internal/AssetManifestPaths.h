#pragma once
#include <filesystem>
#include <optional>
namespace gts::tools
{
    std::optional<std::filesystem::path> pathRelativeToResourceAssets(const std::filesystem::path& path);
}
