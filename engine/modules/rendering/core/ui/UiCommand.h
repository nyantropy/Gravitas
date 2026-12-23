#pragma once

#include <cstdint>
#include <vector>

#include "GlmConfig.h"
#include "ResourceTypes.h"
#include "RenderViewport.h"

// Vertex format for UI primitives (colored quads, textured quads).
struct UiVertex
{
    glm::vec2 pos;
    glm::vec2 uv    = {0.0f, 0.0f};
    glm::vec4 color = {1.0f, 1.0f, 1.0f, 1.0f};
};

enum class UiDrawType
{
    ColoredQuad,
    TexturedQuad
};

struct UiDrawCommand
{
    UiDrawType      type        = UiDrawType::ColoredQuad;
    texture_id_type textureID   = 0;
    uint32_t        indexOffset = 0;
    uint32_t        indexCount  = 0;
    RenderViewportRect clip{0, 0, 0, 0};
};

// All renderer-facing UI draw data for one frame.
struct UiCommandBuffer
{
    std::vector<UiVertex>      vertices;
    std::vector<uint32_t>      indices;
    std::vector<UiDrawCommand> commands;

    bool empty() const;

    void clear();

    void addDrawCommand(UiDrawType type, texture_id_type textureID, uint32_t indexOffset, uint32_t indexCount);

    void addTexturedQuadUv(float           x,
                           float           y,
                           float           w,
                           float           h,
                           texture_id_type texID,
                           glm::vec2       uvMin,
                           glm::vec2       uvMax,
                           glm::vec4       tint = {1.0f, 1.0f, 1.0f, 1.0f});

    void addTexturedQuadUvRotated(float           x,
                                  float           y,
                                  float           w,
                                  float           h,
                                  texture_id_type texID,
                                  glm::vec2       uvMin,
                                  glm::vec2       uvMax,
                                  float           rotation,
                                  glm::vec4       tint           = {1.0f, 1.0f, 1.0f, 1.0f},
                                  float           viewportAspect = 1.0f);

    void addTexturedQuad(
        float x, float y, float w, float h, texture_id_type texID, glm::vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f});

    void addGlyphBatch(const std::vector<UiVertex>& glyphVerts,
                       const std::vector<uint32_t>& glyphIndices,
                       texture_id_type              atlasTexture);

    void addColoredQuad(float x, float y, float w, float h, glm::vec4 color);

    void addColoredPolygon(const std::vector<glm::vec2>& points, glm::vec4 color);

    void addColoredLine(glm::vec2 start, glm::vec2 end, float thickness, glm::vec4 color);

    private:
    void appendQuadIndices(uint32_t base);
};
