#pragma once

#include <vulkan/vulkan.h>

#include <vector>

#include "VulkanInstanceConfig.h"

class VulkanInstance
{
    public:
    VulkanInstance(VulkanInstanceConfig config);
    ~VulkanInstance();
    VulkanInstance(const VulkanInstance&)            = delete;
    VulkanInstance& operator=(const VulkanInstance&) = delete;

    VkInstance getInstance() const;

    private:
    VkInstance           instance = VK_NULL_HANDLE;
    VulkanInstanceConfig config;

    std::vector<const char*>            validationLayers = {"VK_LAYER_KHRONOS_validation"};
    VkDebugUtilsMessengerEXT            debugMessenger   = VK_NULL_HANDLE;
    PFN_vkDestroyDebugUtilsMessengerEXT destroyMessenger = nullptr;
};
