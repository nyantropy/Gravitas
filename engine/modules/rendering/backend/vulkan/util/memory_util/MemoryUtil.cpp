#include "MemoryUtil.h"

#include <cstdint>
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
    const VkDeviceMemory memory = allocateMemory(device, physicalDevice, requirements, properties);
    const VkResult       result = vkBindImageMemory(device, image, memory, 0);
    if (result != VK_SUCCESS)
    {
        vkFreeMemory(device, memory, nullptr);
        requireVulkanSuccess(result, "failed to bind image memory");
    }
    imageMemory = memory;
}

VkDeviceMemory MemoryUtil::allocateMemory(VkDevice                    device,
                                          VkPhysicalDevice            physicalDevice,
                                          const VkMemoryRequirements& requirements,
                                          VkMemoryPropertyFlags       required,
                                          VkMemoryPropertyFlags       preferred)
{
    VkPhysicalDeviceMemoryProperties available{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &available);
    const uint32_t missing     = available.memoryTypeCount;
    uint32_t       firstChoice = missing;
    uint32_t       fallback    = missing;
    for (uint32_t i = 0; i < available.memoryTypeCount; ++i)
    {
        const auto& type = available.memoryTypes[i];
        if (!(requirements.memoryTypeBits & (1u << i)) || (type.propertyFlags & required) != required)
            continue;
        if (requirements.size > available.memoryHeaps[type.heapIndex].size)
            continue;
        auto& choice = (type.propertyFlags & preferred) == preferred ? firstChoice : fallback;
        if (choice == missing)
            choice = i;
        if (firstChoice != missing && (!preferred || fallback != missing))
            break;
    }
    if (firstChoice == missing && fallback == missing)
        throw std::runtime_error("No suitable Vulkan memory type available");

    VkMemoryAllocateInfo allocation{};
    allocation.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize  = requirements.size;
    allocation.memoryTypeIndex = firstChoice != missing ? firstChoice : fallback;
    VkDeviceMemory memory      = VK_NULL_HANDLE;
    VkResult       result      = vkAllocateMemory(device, &allocation, nullptr, &memory);
    // A small host-visible VRAM heap can fill up even when system memory is available.
    if (result == VK_ERROR_OUT_OF_DEVICE_MEMORY && firstChoice != missing && fallback != missing)
    {
        allocation.memoryTypeIndex = fallback;
        result                     = vkAllocateMemory(device, &allocation, nullptr, &memory);
    }
    requireVulkanSuccess(result, "failed to allocate Vulkan memory");
    return memory;
}
