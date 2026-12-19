#include "RenderSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

std::optional<Extent2D> resolveRenderExtent(const RenderResolutionSettings& settings, Extent2D output)
{
    if (output.width == 0 || output.height == 0)
        return std::nullopt;

    switch (settings.mode)
    {
    case RenderResolutionMode::MatchOutput:
        return output;
    case RenderResolutionMode::Fixed:
        if (settings.fixedExtent.width == 0 || settings.fixedExtent.height == 0)
            return std::nullopt;
        return settings.fixedExtent;
    case RenderResolutionMode::ScaleOutput:
    {
        if (!std::isfinite(settings.scale) || settings.scale <= 0.0f)
            return std::nullopt;
        const double width  = std::max(1.0, std::round(output.width * double(settings.scale)));
        const double height = std::max(1.0, std::round(output.height * double(settings.scale)));
        if (width > std::numeric_limits<uint32_t>::max() || height > std::numeric_limits<uint32_t>::max())
            return std::nullopt;
        return Extent2D{static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    }
    }
    return std::nullopt;
}
