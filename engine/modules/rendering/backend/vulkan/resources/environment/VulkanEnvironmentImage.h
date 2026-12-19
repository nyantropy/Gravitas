#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

class VulkanBackendContext;

namespace gts::vulkan
{
    class VulkanEnvironmentImage
    {
        public:
        VulkanEnvironmentImage(VulkanBackendContext&     backendContext,
                               uint32_t                  width,
                               uint32_t                  height,
                               uint32_t                  layers,
                               uint32_t                  mipLevels,
                               VkFormat                  format,
                               VkImageViewType           viewType,
                               VkImageCreateFlags        flags,
                               const std::vector<float>& rgbaData);

        ~VulkanEnvironmentImage();

        VulkanEnvironmentImage(const VulkanEnvironmentImage&)            = delete;
        VulkanEnvironmentImage& operator=(const VulkanEnvironmentImage&) = delete;

        VkImageView getImageView() const;
        VkSampler   getSampler() const;

        private:
        VulkanBackendContext& backendContext;

        uint32_t layers    = 1;
        uint32_t mipLevels = 1;

        VkImage        image     = VK_NULL_HANDLE;
        VkDeviceMemory memory    = VK_NULL_HANDLE;
        VkImageView    imageView = VK_NULL_HANDLE;
        VkSampler      sampler   = VK_NULL_HANDLE;

        void releaseResources();
        void transition(VkCommandBuffer commandBuffer, VkImageLayout oldLayout, VkImageLayout newLayout);
    };

} // namespace gts::vulkan
