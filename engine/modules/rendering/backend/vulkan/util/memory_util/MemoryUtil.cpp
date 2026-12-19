#include "MemoryUtil.h"

#include <stdexcept>

#include "VulkanResult.h"

void MemoryUtil::allocateImageMemory(VkDevice              device,
                                     VkPhysicalDevice      physicalDevice,
                                     VkImage               image,
                                     VkMemoryPropertyFlags properties,
                                     VkDeviceMemory&       imageMemory)
{
    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device, image, &requirements);
    VkMemoryAllocateInfo allocation{};
    allocation.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize  = requirements.size;
    allocation.memoryTypeIndex = findMemoryType(physicalDevice, requirements.memoryTypeBits, properties);
    VkDeviceMemory memory      = VK_NULL_HANDLE;
    requireVulkanSuccess(vkAllocateMemory(device, &allocation, nullptr, &memory), "failed to allocate image memory");
    const VkResult result = vkBindImageMemory(device, image, memory, 0);
    if (result != VK_SUCCESS)
    {
        vkFreeMemory(device, memory, nullptr);
        requireVulkanSuccess(result, "failed to bind image memory");
    }
    imageMemory = memory;
}

uint32_t
MemoryUtil::findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties)
{
    VkPhysicalDeviceMemoryProperties available{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &available);
    for (uint32_t i = 0; i < available.memoryTypeCount; ++i)
    {
        if ((typeFilter & (1u << i)) && (available.memoryTypes[i].propertyFlags & properties) == properties)
            return i;
    }
    throw std::runtime_error("failed to find suitable memory type!");
}
