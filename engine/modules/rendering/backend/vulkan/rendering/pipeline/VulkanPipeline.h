#pragma once
#include <vulkan/vulkan.h>
class VulkanBackendContext;
class DescriptorSetManager;
struct VulkanPipelineConfig;
class VulkanPipeline
{
    public:
    VulkanPipeline(VulkanBackendContext&       backendContext,
                   DescriptorSetManager&       descriptorSetManager,
                   const VulkanPipelineConfig& config);
    ~VulkanPipeline();
    VulkanPipeline(const VulkanPipeline&)             = delete;
    VulkanPipeline&  operator=(const VulkanPipeline&) = delete;
    VkPipelineLayout getPipelineLayout() const;
    VkPipeline       getPipeline() const;

    private:
    VulkanBackendContext& backendContext;
    VkPipelineLayout      pipelineLayout   = VK_NULL_HANDLE;
    VkPipeline            graphicsPipeline = VK_NULL_HANDLE;
};
