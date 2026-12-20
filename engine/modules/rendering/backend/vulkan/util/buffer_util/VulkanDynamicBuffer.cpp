#include "VulkanDynamicBuffer.h"

#include <algorithm>
#include <cstring>
#include <limits>

#include "BufferUtil.h"
#include "VulkanBackendContext.h"

VulkanDynamicBuffer::VulkanDynamicBuffer(VulkanBackendContext& backendContext,
                                         VkBufferUsageFlags    usage,
                                         VkDeviceSize          initialBytes)
    : backendContext(backendContext), usage(usage), initialBytes(initialBytes)
{
}

VulkanDynamicBuffer::~VulkanDynamicBuffer()
{
    for (auto& frame : frames)
        releaseAllocation(frame);
}

// Ensure the buffer can hold at least neededBytes. Reallocates (doubling) if needed.
VkBuffer VulkanDynamicBuffer::upload(uint32_t currentFrame, std::span<const std::byte> data)
{
    if (data.empty())
        return VK_NULL_HANDLE;

    auto&              frame       = frames.at(currentFrame);
    const VkDeviceSize neededBytes = data.size_bytes();
    if (neededBytes > frame.capacityBytes)
    {
        // Resizes are rare, but the old buffer may still be referenced by an
        // in-flight command buffer from another frame slot.
        // Each slot now owns its allocation. The renderer waited for this slot's fence.
        Allocation next;
        next.capacityBytes = neededBytes > std::numeric_limits<VkDeviceSize>::max() / 2
                                 ? neededBytes
                                 : std::max(initialBytes, neededBytes * 2);
        BufferUtil::createMappedBuffer(backendContext.device(),
                                       backendContext.physicalDevice(),
                                       next.capacityBytes,
                                       usage,
                                       next.buffer,
                                       next.memory,
                                       next.mapped);
        releaseAllocation(frame);
        frame = next;
    }

    std::memcpy(frame.mapped, data.data(), data.size_bytes());
    return frame.buffer;
}

void VulkanDynamicBuffer::releaseAllocation(Allocation& allocation)
{
    if (allocation.mapped != nullptr)
        vkUnmapMemory(backendContext.device(), allocation.memory);
    vkDestroyBuffer(backendContext.device(), allocation.buffer, nullptr);
    vkFreeMemory(backendContext.device(), allocation.memory, nullptr);
    allocation = {};
}
