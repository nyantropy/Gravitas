#include "AssetCatalog.h"

#include <stdexcept>
#include <utility>
#include "GtsJsonParser.h"

namespace gts::assets
{
    AssetCatalog::AssetCatalog(const std::filesystem::path& resources) : root(resources)
    {
        for (const auto kind : {AssetKind::Model, AssetKind::Prefab, AssetKind::Material})
        {
            const bool modelFile = kind == AssetKind::Model;
            const auto directory = resources / (modelFile                     ? "assets"
                                                : kind == AssetKind::Material ? "materials"
                                                                              : "prefabs");
            if (!std::filesystem::exists(directory))
                continue;
            for (const auto& file : std::filesystem::recursive_directory_iterator(directory))
            {
                const auto& path = file.path();
                if (!file.is_regular_file() ||
                    (modelFile ? path.filename() != "asset.json" : path.extension() != ".json"))
                    continue;

                AssetKey      key{kind, {}};
                AssetLocation location{path, {}};
                if (modelFile)
                {
                    auto manifest        = loadAssetManifestOrThrow(path.string());
                    key.id               = manifest.id;
                    location.displayName = manifest.displayName;
                    models.emplace(key.id, std::move(manifest));
                }
                else if (kind == AssetKind::Material)
                {
                    try
                    {
                        auto material        = loadMaterial(path, root);
                        key.id               = material.id;
                        location.displayName = material.displayName;
                        materials.emplace(key.id, std::move(material));
                    }
                    catch (const std::exception& error)
                    {
                        throw std::runtime_error(path.string() + ": " + error.what());
                    }
                }
                else
                {
                    try
                    {
                        const auto json    = GtsJsonParser::loadFile(path);
                        const auto version = json.requireInt32("version");
                        if (version != CompositionVersion)
                            throw std::runtime_error("Unsupported composition version " + std::to_string(version) +
                                                     ", expected " + std::to_string(CompositionVersion));
                        key.id               = json.requireNonBlankString("id");
                        location.displayName = json.requireNonBlankString("name");
                    }
                    catch (const std::exception& error)
                    {
                        throw std::runtime_error(path.string() + ": " + error.what());
                    }
                }
                const auto [it, added] = locations.emplace(key, std::move(location));
                if (!added)
                    throw std::runtime_error("Duplicate ID '" + key.id + "' in " + it->second.path.string() + " and " +
                                             path.string());
            }
        }
    }

    const std::filesystem::path& AssetCatalog::resources() const
    {
        return root;
    }

    const AssetLocation& AssetCatalog::resolve(const AssetKey& key) const
    {
        const auto it = locations.find(key);
        if (it == locations.end())
            throw std::runtime_error(std::string(key.kind == AssetKind::Model      ? "Unknown model ID: "
                                                 : key.kind == AssetKind::Material ? "Unknown material ID: "
                                                                                   : "Unknown prefab ID: ") +
                                     key.id);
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
