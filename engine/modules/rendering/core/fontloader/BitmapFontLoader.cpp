#include "BitmapFontLoader.h"

#include <utility>

#include "IUiResourceProvider.h"
#include "TextureColorSpace.h"

namespace BitmapFontLoader
{
    namespace
    {
        void applyMetric(FontGlyphMetrics metrics, GlyphInfo& glyph)
        {
            if (metrics.sizeX > 0.0f)
                glyph.size.x = metrics.sizeX;
            if (metrics.sizeY > 0.0f)
                glyph.size.y = metrics.sizeY;
            if (metrics.advance > 0.0f)
                glyph.advance = metrics.advance;
        }

    } // namespace

    BitmapFont buildGridFont(texture_id_type    atlasTexture,
                             int                atlasW,
                             int                atlasH,
                             int                cellW,
                             int                cellH,
                             int                cols,
                             const std::string& charOrder,
                             float              lineHeight)
    {
        BitmapFont font;
        font.atlasTexture = atlasTexture;
        font.lineHeight   = lineHeight;

        const float fW         = static_cast<float>(atlasW);
        const float fH         = static_cast<float>(atlasH);
        const float cellAspect = static_cast<float>(cellW) / static_cast<float>(cellH);
        const int   charCount  = static_cast<int>(charOrder.size());

        for (int i = 0; i < charCount; ++i)
        {
            const int col = i % cols;
            const int row = i / cols;

            const int ax0 = col * cellW;
            const int ay0 = row * cellH;
            const int ax1 = ax0 + cellW - 1;
            const int ay1 = ay0 + cellH - 1;

            font.glyphs[charOrder[i]] = GlyphInfo{.uvMin   = {ax0 / fW, ay0 / fH},
                                                  .uvMax   = {(ax1 + 1) / fW, (ay1 + 1) / fH},
                                                  .size    = {cellAspect, 1.0f},
                                                  .bearing = {0.0f, 1.0f},
                                                  .advance = cellAspect};
        }

        return font;
    }

    BitmapFont buildGridFont(texture_id_type atlasTexture, const FontAsset& asset)
    {
        BitmapFont font = buildGridFont(atlasTexture,
                                        static_cast<int>(asset.atlasWidth),
                                        static_cast<int>(asset.atlasHeight),
                                        static_cast<int>(asset.cellWidth),
                                        static_cast<int>(asset.cellHeight),
                                        static_cast<int>(asset.columns),
                                        asset.charOrder,
                                        asset.lineHeight);
        {
            for (auto& glyphEntry : font.glyphs)
            {
                glyphEntry.second.bearing.x = asset.bearingX;
                applyMetric(asset.glyphDefaults, glyphEntry.second);
                const auto overrideIt = asset.glyphOverrides.find(glyphEntry.first);
                if (overrideIt != asset.glyphOverrides.end())
                    applyMetric(overrideIt->second, glyphEntry.second);
            }
        }
        return font;
    }

    BitmapFont load(IUiResourceProvider& resources,
                    const std::string&   atlasPath,
                    int                  atlasW,
                    int                  atlasH,
                    int                  cellW,
                    int                  cellH,
                    int                  cols,
                    const std::string&   charOrder,
                    float                lineHeight,
                    bool                 pixelSampling)
    {
        const texture_id_type atlasTexture = pixelSampling
                                                 ? resources.requestPixelTexture(atlasPath, TextureColorSpace::Linear)
                                                 : resources.requestTexture(atlasPath, TextureColorSpace::Linear);
        return buildGridFont(atlasTexture, atlasW, atlasH, cellW, cellH, cols, charOrder, lineHeight);
    }
} // namespace BitmapFontLoader
