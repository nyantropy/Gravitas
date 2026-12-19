#pragma once

#include <vulkan/vulkan.h>
#include <vector>

#include "QueueFamilyIndices.h"

// same story as all other config objects
struct VulkanLogicalDeviceConfig
{
    VkPhysicalDevice         vkPhysicalDevice = VK_NULL_HANDLE;
    QueueFamilyIndices       queueFamilyIndices;
    std::vector<const char*> physicalDeviceExtensions;
    bool                     requirePresentQueue = true;
};
