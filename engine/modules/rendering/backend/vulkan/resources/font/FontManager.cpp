#include "FontManager.h"
#include <filesystem>
#include <utility>
#include "BitmapFont.h"
#include "BitmapFontLoader.h"
#include "FontAsset.h"
#include "FontAssetIO.h"
#include "TextureManager.h"

struct FontManager::FontResource
{
    FontAsset   asset;
    BitmapFont  font;
    std::string path;
};

FontManager::FontManager(TextureManager& inTextureManager) : textureManager(inTextureManager) {}

font_id_type FontManager::loadFont(const std::string& path)
{
    const std::string key = std::filesystem::path(path).lexically_normal().string();
    auto              it  = pathToID.find(key);
    if (it != pathToID.end())
        return it->second;

    FontAsset asset;
    if (!gts::fonts::loadFontAsset(key, asset))
        return 0;

    const std::filesystem::path atlas(asset.atlasPath);
    const std::string           atlasPath =
        (atlas.is_absolute() ? atlas : std::filesystem::path(key).parent_path() / atlas).lexically_normal().string();
    const texture_id_type atlasTexture =
        textureManager.loadTexture(atlasPath, asset.pixelSampling, false, TextureColorSpace::Linear);
    if (atlasTexture == 0)
        return 0;

    auto resource   = std::make_unique<FontResource>();
    resource->asset = asset;
    resource->font  = BitmapFontLoader::buildGridFont(atlasTexture, asset);
    resource->path  = key;

    const font_id_type id = nextID++;
    idToFont[id]          = std::move(resource);
    pathToID[key]         = id;
    return id;
}

const BitmapFont* FontManager::getFont(font_id_type id) const
{
    auto it = idToFont.find(id);
    if (it != idToFont.end())
        return &it->second->font;
    return nullptr;
}

FontManager::~FontManager() = default;
