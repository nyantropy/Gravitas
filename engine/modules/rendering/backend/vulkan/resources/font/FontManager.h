#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include "ResourceTypes.h"

class TextureManager;
struct BitmapFont;

class FontManager
{
    private:
    struct FontResource;
    TextureManager&                                                 textureManager;
    std::unordered_map<std::string, font_id_type>                   pathToID;
    std::unordered_map<font_id_type, std::unique_ptr<FontResource>> idToFont;
    font_id_type                                                    nextID = 1;

    public:
    explicit FontManager(TextureManager& inTextureManager);

    ~FontManager();

    font_id_type loadFont(const std::string& path);

    const BitmapFont* getFont(font_id_type id) const;

    private:
};
