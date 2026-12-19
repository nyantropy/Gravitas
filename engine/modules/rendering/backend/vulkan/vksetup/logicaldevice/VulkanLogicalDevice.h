#pragma once

#include <vulkan/vulkan.h>
#include <vector>

#include "VulkanLogicalDeviceConfig.h"
#include "QueueFamilyIndices.h"

class VulkanLogicalDevice
{
    private:
    VkDevice      device        = VK_NULL_HANDLE;
    VkQueue       graphicsQueue = VK_NULL_HANDLE;
    VkQueue       presentQueue  = VK_NULL_HANDLE;
    VkCommandPool commandPool   = VK_NULL_HANDLE;

    VulkanLogicalDeviceConfig config;

    public:
    VulkanLogicalDevice(VulkanLogicalDeviceConfig config);
    ~VulkanLogicalDevice();
    VulkanLogicalDevice(const VulkanLogicalDevice&)            = delete;
    VulkanLogicalDevice& operator=(const VulkanLogicalDevice&) = delete;
    VkDevice             getDevice() const;
    VkQueue              getGraphicsQueue() const;
    VkQueue              getPresentQueue() const;
    VkCommandPool        getCommandPool() const;
};