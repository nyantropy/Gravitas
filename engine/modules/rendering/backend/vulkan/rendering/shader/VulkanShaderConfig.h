#pragma once

#include <vulkan/vulkan.h>
#include <string>

struct VulkanShaderConfig
{
    VkDevice    vkDevice = VK_NULL_HANDLE;
    std::string shaderFile;
};
