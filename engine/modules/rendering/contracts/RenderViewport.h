#pragma once

struct RenderViewportRect
{
    int x      = 0;
    int y      = 0;
    int width  = 1;
    int height = 1;

    bool operator==(const RenderViewportRect&) const = default;

    static RenderViewportRect full(int windowWidth, int windowHeight);

    bool valid() const;

    float aspect() const;

    RenderViewportRect clampedTo(int targetWidth, int targetHeight) const;

    bool remapPointer(float pixelX, float pixelY, float& outX, float& outY) const;
};

struct RenderViewportFrame
{
    RenderViewportRect sceneRenderViewport;
    RenderViewportRect outputViewport;
    bool               constrained = false;
    bool               sceneVisible = true;
};
