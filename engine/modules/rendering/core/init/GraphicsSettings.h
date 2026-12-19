#pragma once

#include <string>

#include "WindowSettings.h"
#include "PresentationSettings.h"
#include "RenderSettings.h"
#include "time/FramePacingSettings.h"

// actual graphics settings, changing these changes how the engine behaves
struct GraphicsSettings
{
    WindowSettings       window;
    PresentationSettings presentation;
    RenderSettings       rendering;
    FramePacingSettings  framePacing;
};

std::string validateGraphicsSettings(const GraphicsSettings& settings);
