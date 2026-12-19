#pragma once

#include <string>

#include "BitmapFont.h"
#include "FontAsset.h"
class IUiResourceProvider;

// Utility for loading a uniform-grid bitmap font atlas.
// Each row of cells shares the same width/height; characters are packed
// left-to-right, top-to-bottom in the atlas following charOrder.
//
// All glyphs receive uniform monospaced metrics normalized to cell height:
//   size = (cellW / cellH, 1), bearing = (0, 1), advance = cellW / cellH.
namespace BitmapFontLoader
{

    BitmapFont buildGridFont(texture_id_type    atlasTexture,
                             int                atlasW,
                             int                atlasH,
                             int                cellW,
                             int                cellH,
                             int                cols,
                             const std::string& charOrder,
                             float              lineHeight);

    BitmapFont buildGridFont(texture_id_type atlasTexture, const FontAsset& asset);

    // atlasW/atlasH  : atlas dimensions in pixels
    // cellW/cellH    : glyph cell size in pixels
    // cols           : cells per row in the atlas
    // charOrder      : characters listed in atlas order (null terminator not counted)
    // lineHeight     : vertical advance per line in world units
    // pixelSampling  : true → nearest-neighbour (requestPixelTexture); false → bilinear
    BitmapFont load(IUiResourceProvider& resources,
                    const std::string&   atlasPath,
                    int                  atlasW,
                    int                  atlasH,
                    int                  cellW,
                    int                  cellH,
                    int                  cols,
                    const std::string&   charOrder,
                    float                lineHeight,
                    bool                 pixelSampling = true);
} // namespace BitmapFontLoader
