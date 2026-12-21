#pragma once

#include <cstdint>

// config for a concrete Vulkan Renderer
struct RendererConfig
{
    bool     hdrSceneColor                = false;
    bool     headless                     = false;
    bool     internalScalingEnabled       = false;
    bool     enableGpuTimestamps          = false;
    uint32_t renderWidth                  = 1;
    uint32_t renderHeight                 = 1;
    uint32_t maxScreenshotsPerRun         = 64;
    float    minSecondsBetweenScreenshots = 0.25f;
};
