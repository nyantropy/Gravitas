#pragma once

#include <array>
#include <vulkan/vulkan.h>

struct VulkanStaticVertexDescription
{
    static VkVertexInputBindingDescription getBindingDescription();

    static std::array<VkVertexInputAttributeDescription, 5> getAttributeDescriptions();
};
