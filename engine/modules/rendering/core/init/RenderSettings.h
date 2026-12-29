#pragma once

#include <optional>

#include "../viewport/Extent2D.h"

enum class RenderResolutionMode
{
    MatchOutput = 0,
    Fixed       = 1,
    ScaleOutput = 2
};

struct RenderResolutionSettings
{
    RenderResolutionMode mode        = RenderResolutionMode::MatchOutput;
    Extent2D             fixedExtent = {1920, 1080};
    float                scale       = 1.0f;
};

enum class ShadowQuality
{
    Off,
    Low,
    Medium,
    High
};

struct LightingSettings
{
    bool          bloomEnabled  = true;
    ShadowQuality shadowQuality = ShadowQuality::High;
};

// how the scene is rendered
struct RenderSettings
{
    RenderResolutionSettings resolution;

    // enable frustum culling - entities without a BoundsComponent are never culled regardless of this flag
    // set to false to disable culling globally (useful for debugging)
    // belongs here because it is not part of the main draw pipeline as of right now, instead being a cpu pass before
    // drawcalls execute
    bool             frustumCullingEnabled = true;
    LightingSettings lighting;
};

std::optional<Extent2D> resolveRenderExtent(const RenderResolutionSettings& settings, Extent2D output);
