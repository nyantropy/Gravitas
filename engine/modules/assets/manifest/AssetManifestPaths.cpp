#include "AssetManifestPaths.h"
#include <vector>
namespace gts::assets
{
    std::optional<std::filesystem::path> pathRelativeToResourceAssets(const std::filesystem::path& path)
    {
        std::vector<std::filesystem::path> parts;
        for (const auto& part : path.lexically_normal())
            if (part != ".")
                parts.push_back(part);
        for (size_t i = 0; i + 1u < parts.size(); ++i)
        {
            if (parts[i] != "resources" || parts[i + 1u] != "assets")
                continue;
            std::filesystem::path relative;
            for (size_t j = i + 2u; j < parts.size(); ++j)
                relative /= parts[j];
            return relative;
        }
        return std::nullopt;
    }
} // namespace gts::assets
