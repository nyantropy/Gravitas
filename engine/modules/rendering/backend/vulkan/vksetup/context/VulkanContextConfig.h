#pragma once

#include <vector>
#include <cstdint>
#include <string>

class OutputWindow;
#include "PresentationSettings.h"

// all configuration settings for the Vulkan Context object
struct VulkanContextConfig
{
    // needed for validation
    bool enableValidationLayers = false;

    // needed for VulkanInstance
    std::vector<const char*> vulkanInstanceExtensions;
    std::string              applicationName;

    // needed for WindowSurface
    // Optional host-owned borrow; required when a window extent is needed.
    OutputWindow*         outputWindowPtr       = nullptr;
    PresentModePreference presentModePreference = PresentModePreference::Immediate;

    bool     enableSurfaceSupport = true;
    uint32_t renderWidth          = 1;
    uint32_t renderHeight         = 1;

    // std::string appname;

    // std::vector<const char*> extensions;
};
