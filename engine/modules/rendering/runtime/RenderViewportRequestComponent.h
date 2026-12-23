#pragma once

#include "RenderViewport.h"

struct RenderViewportRequestComponent
{
    RenderViewportRect bounds{0, 0, 0, 0};
    bool               sceneVisible = true;
};
