#pragma once

#include <compare>
#include <array>
#include <filesystem>
#include <map>
#include <string>

#include "AssetManifest.h"
#include "MaterialResource.h"

namespace gts::assets
{
    inline constexpr int CompositionVersion = 8;

    enum class AssetKind
    {
        Model,
        Prefab,
        Material,
        Particle,
        Texture,
        Font,
        Dialogue,
        Presentation
    };

    struct AssetKey
    {
        AssetKind   kind;
        std::string id;
        auto        operator<=>(const AssetKey&) const = default;
    };

    inline constexpr std::array textureRoles{"base-color",
                                             "normal",
                                             "metallic-roughness",
                                             "emissive",
                                             "ramp",
                                             "particle",
                                             "ui",
                                             "data",
                                             "ambient-occlusion",
                                             "font-atlas"};

    bool supportsParticleTexture(const std::string& role);

    struct AssetLocation
    {
        std::filesystem::path path;
        std::string           displayName;
        std::string           textureRole{};
        bool                  mipmaps = false;
    };

    class AssetCatalog
    {
        public:
        explicit AssetCatalog(const std::filesystem::path& resources);
        const std::filesystem::path&             resources() const;
        const AssetLocation&                     resolve(const AssetKey& key) const;
        const std::map<AssetKey, AssetLocation>& entries() const;
        const AssetManifest&                     model(const std::string& id) const;

        const MaterialResource& material(const std::string& id) const;

        private:
        std::map<std::string, MaterialResource> materials;
        std::filesystem::path                   root;
        std::map<AssetKey, AssetLocation>       locations;
        std::map<std::string, AssetManifest>    models;
    };
} // namespace gts::assets
