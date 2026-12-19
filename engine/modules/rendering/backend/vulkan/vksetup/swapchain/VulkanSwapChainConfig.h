#pragma once

#include <vulkan/vulkan.h>

#include "OutputWindow.h"
#include "SwapChainSupportDetails.h"
#include "QueueFamilyIndices.h"
#include "PresentationSettings.h"

// same story as all other config objects
struct VulkanSwapChainConfig
{
    VkSurfaceKHR            vkSurface = VK_NULL_HANDLE;
    VkDevice                vkDevice  = VK_NULL_HANDLE;
    SwapChainSupportDetails swapChainSupportDetails;
    QueueFamilyIndices      queueFamilyIndices;
    // Optional host-owned borrow; required when a window extent is needed.
    OutputWindow*         outputWindowPtr       = nullptr;
    PresentModePreference presentModePreference = PresentModePreference::Immediate;
};
