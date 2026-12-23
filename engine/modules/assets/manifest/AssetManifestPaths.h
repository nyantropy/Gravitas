#pragma once
#include <filesystem>
#include <optional>
namespace gts::assets
{
    std::optional<std::filesystem::path> pathRelativeToResourceAssets(const std::filesystem::path& path);
}
