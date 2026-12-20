#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vulkan/vulkan.h>

#include "GraphicsConstants.h"

class VulkanBackendContext;

// Host-visible, persistently-mapped GPU buffer that grows on demand.
// Owns its VkBuffer, VkDeviceMemory, and mapped pointer.
// Capacity is tracked in bytes. Call ensureCapacity before writing each frame.
// upload now handles capacity and returns the buffer for the fenced frame slot.
// Use for vertex and index buffers that are updated every frame.
class VulkanDynamicBuffer
{
    public:
    VulkanDynamicBuffer(VulkanBackendContext& backendContext, VkBufferUsageFlags usage, VkDeviceSize initialBytes);

    ~VulkanDynamicBuffer();

    // Ensure the buffer can hold at least neededBytes. Reallocates (doubling) if needed.
    VkBuffer upload(uint32_t currentFrame, std::span<const std::byte> data);

    VulkanDynamicBuffer(const VulkanDynamicBuffer&)            = delete;
    VulkanDynamicBuffer& operator=(const VulkanDynamicBuffer&) = delete;

    private:
    struct Allocation
    {
        VkBuffer       buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        // SDK-mapped view, invalidated when its allocation is replaced.
        void*        mapped        = nullptr;
        VkDeviceSize capacityBytes = 0;
    };

    // Required borrow; the context/device must outlive this allocation owner.
    VulkanBackendContext&                                           backendContext;
    const VkBufferUsageFlags                                        usage;
    const VkDeviceSize                                              initialBytes;
    std::array<Allocation, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> frames{};

    void releaseAllocation(Allocation& allocation);
};
