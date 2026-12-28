#pragma once

#include "RenderViewport.h"

struct RenderViewportRequestComponent
{
    RenderViewportRect bounds{0, 0, 0, 0};
    bool               sceneVisible = true;
    // Render the scene behind an independent surface without scene UI or input.
    bool sceneBackdrop = false;
};
