#include "UiSurfaceMetrics.h"

#include <cmath>

namespace
{
    RenderViewportRect roundedPixels(const UiRect& rect, const RenderViewportRect& extent)
    {
        return {static_cast<int>(std::lround(rect.x * extent.width)),
                static_cast<int>(std::lround(rect.y * extent.height)),
                static_cast<int>(std::lround(rect.width * extent.width)),
                static_cast<int>(std::lround(rect.height * extent.height))};
    }
} // namespace

UiSurfaceMetrics::UiSurfaceMetrics(int outputWidth, int outputHeight, UiRect bounds)
    : framebuffer(RenderViewportRect::full(outputWidth, outputHeight)), screenBounds(bounds),
      extent(RenderViewportRect::full(static_cast<int>(std::lround(framebuffer.width * bounds.width)),
                                      static_cast<int>(std::lround(framebuffer.height * bounds.height)))),
      pixel{1.0f / extent.width, 1.0f / extent.height}
{
}

const RenderViewportRect& UiSurfaceMetrics::output() const
{
    return framebuffer;
}

int UiSurfaceMetrics::pixelWidth() const
{
    return extent.width;
}

int UiSurfaceMetrics::pixelHeight() const
{
    return extent.height;
}

float UiSurfaceMetrics::aspect() const
{
    return extent.aspect();
}

UiVec2 UiSurfaceMetrics::unitsPerPixel() const
{
    return pixel;
}

float UiSurfaceMetrics::normalizedWidth(float pixels) const
{
    return pixels / extent.width;
}

float UiSurfaceMetrics::normalizedHeight(float pixels) const
{
    return pixels / extent.height;
}

UiRect UiSurfaceMetrics::fromPixels(const RenderViewportRect& pixels) const
{
    return {normalizedWidth(pixels.x),
            normalizedHeight(pixels.y),
            normalizedWidth(pixels.width),
            normalizedHeight(pixels.height)};
}

RenderViewportRect UiSurfaceMetrics::toPixels(const UiRect& local) const
{
    return roundedPixels(local, extent);
}

UiVec2 UiSurfaceMetrics::toLocal(UiVec2 screen) const
{
    return {screenBounds.width > 0 ? (screen.x - screenBounds.x) / screenBounds.width : screen.x,
            screenBounds.height > 0 ? (screen.y - screenBounds.y) / screenBounds.height : screen.y};
}

UiVec2 UiSurfaceMetrics::toScreen(UiVec2 local) const
{
    return {screenBounds.x + local.x * screenBounds.width, screenBounds.y + local.y * screenBounds.height};
}

RenderViewportRect UiSurfaceMetrics::toWindowPixels(const UiRect& local) const
{
    const UiVec2 origin = toScreen({local.x, local.y});
    return roundedPixels({origin.x, origin.y, local.width * screenBounds.width, local.height * screenBounds.height},
                         framebuffer);
}

UiRect UiSurfaceMetrics::fromWindowPixels(const RenderViewportRect& pixels) const
{
    if (screenBounds.width <= 0 || screenBounds.height <= 0)
        return {};

    const UiVec2 origin =
        toLocal({static_cast<float>(pixels.x) / framebuffer.width, static_cast<float>(pixels.y) / framebuffer.height});
    return {origin.x,
            origin.y,
            pixels.width / (framebuffer.width * screenBounds.width),
            pixels.height / (framebuffer.height * screenBounds.height)};
}
