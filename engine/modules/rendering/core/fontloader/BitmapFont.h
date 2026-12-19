#pragma once

#include <unordered_map>

#include "GlmConfig.h"

#include "ResourceTypes.h"

// UV rectangle + layout metrics for a single glyph in a bitmap atlas.
// All size/bearing/advance values are in pixels (atlas space); scale is
// applied later by WorldTextBindingSystem when generating world-space quads.
// Grid-loaded fonts normalize metrics to cell height; their callers supply the scale.
struct GlyphInfo
{
    glm::vec2 uvMin;   // top-left UV in the atlas  [0..1]
    glm::vec2 uvMax;   // bottom-right UV in the atlas [0..1]
    glm::vec2 size;    // glyph width and height in pixels
    glm::vec2 bearing; // offset from baseline to top-left of glyph (x=right, y=up)
    float     advance; // horizontal advance to next glyph origin
};

// A loaded bitmap font: a GPU texture atlas plus per-character metrics.
// FontManager owns these and gets atlasTexture from TextureManager.
struct BitmapFont
{
    texture_id_type                     atlasTexture = 0;
    std::unordered_map<char, GlyphInfo> glyphs;
    float                               lineHeight = 0.0f;
};
