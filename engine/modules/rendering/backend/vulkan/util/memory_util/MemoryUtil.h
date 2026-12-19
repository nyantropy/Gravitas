#pragma once

#include <cstdint>
#include <vulkan/vulkan.h>

class MemoryUtil
{
    public:
    static void allocateImageMemory(VkDevice              device,
                                    VkPhysicalDevice      physicalDevice,
                                    VkImage               image,
                                    VkMemoryPropertyFlags properties,
                                    VkDeviceMemory&       imageMemory);
    static uint32_t
    findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties);
};
