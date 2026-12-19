#pragma once

#include <array>
#include <vulkan/vulkan.h>

struct VulkanSkinnedVertexDescription
{
    static VkVertexInputBindingDescription getBindingDescription();

    static std::array<VkVertexInputAttributeDescription, 7> getAttributeDescriptions();
};
