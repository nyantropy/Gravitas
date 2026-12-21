#pragma once

#include <span>
#include "GlmConfig.h"
#include "LightingFrameData.h"
#include <vulkan/vulkan.h>

class VulkanBackendContext;
struct RenderViewportRect;

class PointLightGrid
{
    public:
    PointLightGrid(const VulkanBackendContext& context, VkDescriptorSetLayout cameraLayout);
    ~PointLightGrid();
    PointLightGrid(const PointLightGrid&)            = delete;
    PointLightGrid& operator=(const PointLightGrid&) = delete;

    static VkDeviceSize bufferSize();

    void record(VkCommandBuffer                                      cmd,
                VkDescriptorSet                                      cameraSet,
                VkBuffer                                             buffer,
                std::span<const gts::rendering::PointLightFrameData> lights,
                const glm::vec3&                                     cameraPosition,
                const RenderViewportRect&                            viewport) const;

    private:
    VkDevice         device;
    VkPipelineLayout layout   = VK_NULL_HANDLE;
    VkPipeline       pipeline = VK_NULL_HANDLE;
};
