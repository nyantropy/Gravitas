#pragma once

#include <vulkan/vulkan.h>

#include "VulkanSurfaceConfig.h"

class GLFWVulkanSurface
{
    public:
    GLFWVulkanSurface(VulkanSurfaceConfig config);
    ~GLFWVulkanSurface();
    GLFWVulkanSurface(const GLFWVulkanSurface&)            = delete;
    GLFWVulkanSurface& operator=(const GLFWVulkanSurface&) = delete;
    VkSurfaceKHR       getSurface() const;

    private:
    VulkanSurfaceConfig config;
    VkSurfaceKHR        surface = VK_NULL_HANDLE;
};
