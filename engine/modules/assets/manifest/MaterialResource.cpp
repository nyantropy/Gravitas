#include "MaterialResource.h"

#include <stdexcept>
#include "GtsJsonParser.h"

namespace gts::assets
{
    MaterialResource loadMaterial(const std::filesystem::path& path, const std::filesystem::path& resources)
    {
        const auto relative = std::filesystem::weakly_canonical(path).lexically_relative(
            std::filesystem::weakly_canonical(resources / "materials"));
        if (relative.empty() || *relative.begin() == "..")
            throw std::runtime_error("Material outside resources/materials");
        const auto json = GtsJsonParser::loadFile(path);
        if (json.requireInt32("version") != 1)
            throw std::runtime_error("Unsupported material version, expected 1");
        MaterialResource result;
        result.id          = json.requireNonBlankString("id");
        result.displayName = json.requireNonBlankString("displayName");
        if (result.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") !=
            std::string::npos)
            throw std::runtime_error("Invalid material ID: " + result.id);
        return result;
    }
} // namespace gts::assets
