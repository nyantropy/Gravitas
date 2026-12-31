#include "Uuid.h"
#include <string_view>
#include <algorithm>
#include "AssetCatalog.h"

#include <stdexcept>
#include <utility>
#include "GtsJsonParser.h"

namespace gts::assets
{
    bool supportsParticleTexture(const std::string& role)
    {
        return role == "particle" || role == "base-color";
    }

    AssetCatalog::AssetCatalog(const std::filesystem::path& resources) : root(resources)
    {
        namespace fs = std::filesystem;
        std::map<std::string, fs::path>    identities;
        std::map<std::string, std::string> atlases;
        const auto                         add = [&](AssetKind kind, const std::string& id, AssetLocation location)
        {
            if (!Uuid::valid(id))
                throw std::runtime_error(location.path.string() + ": invalid asset UUID " + id);
            const auto [it, inserted] = identities.emplace(id, location.path);
            if (!inserted)
                throw std::runtime_error("Duplicate UUID " + id + " in " + it->second.string() + " and " +
                                         location.path.string());
            locations.emplace(AssetKey{kind, id}, std::move(location));
        };
        // Materials resolve texture slots while loading, so index images first.
        for (const auto folder : {"textures",
                                  "pictures",
                                  "fonts",
                                  "assets",
                                  "particles",
                                  "prefabs",
                                  "materials",
                                  "dialogues",
                                  "presentations"})
        {
            const auto directory = root / folder;
            if (!fs::exists(directory))
                continue;
            const auto category = std::string_view(folder);
            for (const auto& file : fs::recursive_directory_iterator(directory))
            {
                if (!file.is_regular_file())
                    continue;
                const auto& path = file.path();
                const auto  ext  = path.extension();
                try
                {
                    if (category == "textures" || category == "pictures" || category == "fonts")
                    {
                        if (ext == ".meta" && !fs::is_regular_file(fs::path(path).replace_extension()))
                            throw std::runtime_error("Orphaned asset metadata");
                        if (category == "fonts" && (ext == ".font" || path.filename().string().ends_with(".font.json")))
                        {
                            const auto font = GtsJsonParser::loadFile(path);
                            if (font.requireInt32("version") != 2)
                                throw std::runtime_error("Expected font version 2");
                            const auto id = font.requireNonBlankString("id");
                            add(AssetKind::Font, id, {path, font.requireNonBlankString("displayName")});
                            atlases.emplace(id, font.requireNonBlankString("atlasId"));
                            continue;
                        }
                        if (ext != ".png" && ext != ".jpg" && ext != ".jpeg")
                            continue;
                        const auto json = GtsJsonParser::loadFile(path.string() + ".meta");
                        if (json.requireInt32("version") != 1)
                            throw std::runtime_error("Expected asset metadata version 1");
                        const auto& role = json.requireNonBlankString("role");
                        if (std::ranges::find(textureRoles, role) == textureRoles.end())
                            throw std::runtime_error("Invalid texture role: " + role);
                        add(AssetKind::Texture,
                            json.requireNonBlankString("id"),
                            {path, json.requireNonBlankString("displayName"), role, json.requireBool("mipmaps")});
                    }
                    else if (category == "assets")
                    {
                        if (path.filename() != "asset.json")
                            continue;
                        auto model = loadAssetManifestOrThrow(path.string());
                        add(AssetKind::Model, model.id, {path, model.displayName});
                        models.emplace(model.id, std::move(model));
                    }
                    else if (ext == ".json")
                    {
                        if (category == "materials")
                        {
                            auto material = loadMaterial(path, *this);
                            add(AssetKind::Material, material.id, {path, material.displayName});
                            materials.emplace(material.id, std::move(material));
                            continue;
                        }
                        const auto json = GtsJsonParser::loadFile(path);
                        if (category == "particles")
                            add(AssetKind::Particle,
                                json.requireNonBlankString("id"),
                                {path, json.requireObject("metadata").requireNonBlankString("name")});
                        else if (category == "prefabs")
                        {
                            if (json.requireInt32("version") != CompositionVersion)
                                throw std::runtime_error("Expected prefab version " +
                                                         std::to_string(CompositionVersion));
                            add(AssetKind::Prefab,
                                json.requireNonBlankString("id"),
                                {path, json.requireNonBlankString("name")});
                        }
                        else
                            add(category == "dialogues" ? AssetKind::Dialogue : AssetKind::Presentation,
                                json.requireNonBlankString("assetId"),
                                {path, path.stem().string()});
                    }
                }
                catch (const std::exception& error)
                {
                    throw std::runtime_error(path.string() + ": " + error.what());
                }
            }
        }
        for (const auto& [id, atlas] : atlases)
            if (resolve({AssetKind::Texture, atlas}).textureRole != "font-atlas")
                throw std::runtime_error("Expected a font atlas for " + resolve({AssetKind::Font, id}).displayName);
    }

    const std::filesystem::path& AssetCatalog::resources() const
    {
        return root;
    }

    const AssetLocation& AssetCatalog::resolve(const AssetKey& key) const
    {
        const auto it = locations.find(key);
        if (it == locations.end())
            throw std::runtime_error("Unknown asset or incorrect asset kind for UUID " + key.id);
        return it->second;
    }

    const std::map<AssetKey, AssetLocation>& AssetCatalog::entries() const
    {
        return locations;
    }

    const MaterialResource& AssetCatalog::material(const std::string& id) const
    {
        const auto found = materials.find(id);
        if (found == materials.end())
            throw std::runtime_error("Unknown material ID: " + id);
        return found->second;
    }

    const AssetManifest& AssetCatalog::model(const std::string& id) const
    {
        const auto it = models.find(id);
        if (it == models.end())
            throw std::runtime_error("Unknown model ID: " + id);
        return it->second;
    }
} // namespace gts::assets
