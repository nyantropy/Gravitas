#pragma once

#include <vulkan/vulkan.h>
#include <vector>

#include "QueueFamilyIndices.h"
#include "SwapChainSupportDetails.h"

#include "VulkanPhysicalDeviceConfig.h"

class VulkanPhysicalDevice
{
    public:
    // Constructor and Destructor
    VulkanPhysicalDevice(VulkanPhysicalDeviceConfig config);
    ~VulkanPhysicalDevice();

    VkPhysicalDevice                getPhysicalDevice() const;
    const QueueFamilyIndices&       getQueueFamilyIndices() const;
    const SwapChainSupportDetails&  refreshSwapChainSupportDetails();
    const std::vector<const char*>& getPhysicalDeviceExtensions() const;

    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device);

    private:
    VulkanPhysicalDeviceConfig config;

    // the objects we wrap in this class
    VkPhysicalDevice        physicalDevice = VK_NULL_HANDLE;
    QueueFamilyIndices      queueFamilyIndices;
    SwapChainSupportDetails swapChainSupportDetails;

    // physical device extensions
    std::vector<const char*> physicalDeviceExtensions;
};
