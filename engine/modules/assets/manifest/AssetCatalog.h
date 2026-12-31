#pragma once

#include <compare>
#include <filesystem>
#include <map>
#include <string>

#include "AssetManifest.h"

namespace gts::assets
{
    inline constexpr int CompositionVersion = 6;

    enum class AssetKind
    {
        Model,
        Prefab
    };

    struct AssetKey
    {
        AssetKind   kind;
        std::string id;
        auto        operator<=>(const AssetKey&) const = default;
    };

    struct AssetLocation
    {
        std::filesystem::path path;
        std::string           displayName;
    };

    class AssetCatalog
    {
        public:
        explicit AssetCatalog(const std::filesystem::path& resources);
        const std::filesystem::path&             resources() const;
        const AssetLocation&                     resolve(const AssetKey& key) const;
        const std::map<AssetKey, AssetLocation>& entries() const;
        const AssetManifest&                     model(const std::string& id) const;

        private:
        std::filesystem::path                root;
        std::map<AssetKey, AssetLocation>    locations;
        std::map<std::string, AssetManifest> models;
    };
} // namespace gts::assets
