#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "GlmConfig.h"

#include "BitmapFont.h"
#include "GtsStaticVertex.h"
#include "UiCommand.h"
#include "UiTypes.h"

struct WorldTextComponent;

// Converts a WorldTextComponent's string into flat world-space quad geometry
// using an already resolved BitmapFont. Used by WorldTextBindingSystem.
//
// Coordinate convention (world-space, entity local XY plane):
//   X increases rightward, Y increases upward.
//   '\n' : cursor.x = 0, cursor.y -= lineHeight * scale.
//   Quad : top-left = (x0, y0), bottom-right = (x1, y1) with y0 > y1.
namespace GlyphLayoutEngine
{

    float measureUiTextLine(const BitmapFont&   font,
                            std::string_view    text,
                            float               scale,
                            float               letterSpacing,
                            std::vector<float>* caretOffsets = nullptr);

    UiTextMeasurement measureUiText(const BitmapFont&  font,
                                    const std::string& text,
                                    float              scale,
                                    float              maxWidth      = 0.0f,
                                    UiTextWrapMode     wrapMode      = UiTextWrapMode::None,
                                    int                maxLines      = 0,
                                    float              lineHeight    = 1.0f,
                                    float              letterSpacing = 0.0f,
                                    float              verticalScale = 0.0f);

    void appendUiTextInRect(UiCommandBuffer&   buffer,
                            const BitmapFont&  font,
                            const std::string& text,
                            const UiRect&      bounds,
                            const UiRect&      clipRect,
                            float              scale,
                            glm::vec4          color           = {1.0f, 1.0f, 1.0f, 1.0f},
                            UiTextWrapMode     wrapMode        = UiTextWrapMode::None,
                            UiHorizontalAlign  horizontalAlign = UiHorizontalAlign::Left,
                            UiVerticalAlign    verticalAlign   = UiVerticalAlign::Top,
                            int                maxLines        = 0,
                            float              lineHeight      = 1.0f,
                            float              letterSpacing   = 0.0f,
                            float              verticalScale   = 0.0f);

    void buildWorldTextGeometry(const WorldTextComponent&     text,
                                const BitmapFont&             font,
                                std::vector<GtsStaticVertex>& verts,
                                std::vector<uint32_t>&        indices);

    // Builds screen-space glyph quads for UI rendering and appends them to buffer.
    // (x, y) = top-left of text in normalized viewport coords [0..1], Y-down.
    // scale  = size multiplier applied to glyph metrics.
    // color  = per-vertex RGBA tint (default white, fully opaque).
    void appendUiText(UiCommandBuffer&   buffer,
                      const BitmapFont&  font,
                      const std::string& text,
                      float              x,
                      float              y,
                      float              scale,
                      glm::vec4          color         = {1.0f, 1.0f, 1.0f, 1.0f},
                      float              lineHeight    = 1.0f,
                      float              letterSpacing = 0.0f);
} // namespace GlyphLayoutEngine
