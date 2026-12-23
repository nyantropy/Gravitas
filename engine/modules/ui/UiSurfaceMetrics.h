#pragma once

#include "RenderViewport.h"
#include "UiTypes.h"

class UiSurfaceMetrics
{
    public:
    explicit UiSurfaceMetrics(int outputWidth = 1, int outputHeight = 1, UiRect bounds = {0, 0, 1, 1});

    const RenderViewportRect& output() const;
    int                       pixelWidth() const;
    int                       pixelHeight() const;
    float                     aspect() const;
    UiVec2                    unitsPerPixel() const;

    float              normalizedWidth(float pixels) const;
    float              normalizedHeight(float pixels) const;
    UiRect             fromPixels(const RenderViewportRect& pixels) const;
    RenderViewportRect toPixels(const UiRect& local) const;

    UiVec2             toLocal(UiVec2 screen) const;
    UiVec2             toScreen(UiVec2 local) const;
    RenderViewportRect toWindowPixels(const UiRect& local) const;
    UiRect             fromWindowPixels(const RenderViewportRect& pixels) const;

    private:
    RenderViewportRect framebuffer;
    UiRect             screenBounds;
    RenderViewportRect extent;
    UiVec2             pixel;
};
