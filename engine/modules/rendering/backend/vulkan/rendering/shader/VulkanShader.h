#pragma once

#include <vulkan/vulkan.h>

struct VulkanShaderConfig;

class VulkanShader
{
    public:
    explicit VulkanShader(const VulkanShaderConfig& config);
    ~VulkanShader();
    VulkanShader(const VulkanShader&)            = delete;
    VulkanShader& operator=(const VulkanShader&) = delete;

    VkShaderModule getShaderModule() const;

    private:
    VkDevice       device;
    VkShaderModule shaderModule = VK_NULL_HANDLE;
};
