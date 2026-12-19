#include "VulkanDynamicBuffer.h"

#include <limits>

#include "BufferUtil.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

VulkanDynamicBuffer::VulkanDynamicBuffer(VulkanBackendContext& backendContext,
                                         VkBufferUsageFlags    usage,
                                         VkDeviceSize          initialBytes)
    : backendContext(backendContext), usage(usage)
{
    allocate(initialBytes);
}

VulkanDynamicBuffer::~VulkanDynamicBuffer()
{
    releaseAllocation();
}

// Ensure the buffer can hold at least neededBytes. Reallocates (doubling) if needed.
void VulkanDynamicBuffer::ensureCapacity(VkDeviceSize neededBytes)
{
    if (neededBytes <= capacityBytes)
        return;

    // Resizes are rare, but the old buffer may still be referenced by an
    // in-flight command buffer from another frame slot.
    requireVulkanSuccess(vkDeviceWaitIdle(backendContext.device()), "failed to wait before growing a mapped buffer");
    const VkDeviceSize bytes =
        neededBytes > std::numeric_limits<VkDeviceSize>::max() / 2 ? neededBytes : neededBytes * 2;
    allocate(bytes);
}

void* VulkanDynamicBuffer::getMapped() const
{
    return mapped;
}

VkBuffer VulkanDynamicBuffer::getBuffer() const
{
    return buffer;
}

void VulkanDynamicBuffer::allocate(VkDeviceSize bytes)
{
    VkBuffer       nextBuffer = VK_NULL_HANDLE;
    VkDeviceMemory nextMemory = VK_NULL_HANDLE;
    void*          nextMapped = nullptr;
    BufferUtil::createMappedBuffer(
        backendContext.device(), backendContext.physicalDevice(), bytes, usage, nextBuffer, nextMemory, nextMapped);
    releaseAllocation();
    buffer        = nextBuffer;
    memory        = nextMemory;
    mapped        = nextMapped;
    capacityBytes = bytes;
}

void VulkanDynamicBuffer::releaseAllocation()
{
    if (mapped != nullptr)
        vkUnmapMemory(backendContext.device(), memory);
    vkDestroyBuffer(backendContext.device(), buffer, nullptr);
    vkFreeMemory(backendContext.device(), memory, nullptr);
    buffer        = VK_NULL_HANDLE;
    memory        = VK_NULL_HANDLE;
    mapped        = nullptr;
    capacityBytes = 0;
}
