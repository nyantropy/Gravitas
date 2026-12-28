#pragma once

#include <vulkan/vulkan.h>

class MemoryUtil
{
    public:
    static void           allocateImageMemory(VkDevice              device,
                                              VkPhysicalDevice      physicalDevice,
                                              VkImage               image,
                                              VkMemoryPropertyFlags properties,
                                              VkDeviceMemory&       imageMemory);
    static VkDeviceMemory allocateMemory(VkDevice                    device,
                                         VkPhysicalDevice            physicalDevice,
                                         const VkMemoryRequirements& requirements,
                                         VkMemoryPropertyFlags       required,
                                         VkMemoryPropertyFlags       preferred = 0);
};
