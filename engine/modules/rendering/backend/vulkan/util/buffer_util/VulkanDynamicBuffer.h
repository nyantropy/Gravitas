#pragma once

#include <vulkan/vulkan.h>

class VulkanBackendContext;

// Host-visible, persistently-mapped GPU buffer that grows on demand.
// Owns its VkBuffer, VkDeviceMemory, and mapped pointer.
// Capacity is tracked in bytes. Call ensureCapacity before writing each frame.
// Use for vertex and index buffers that are updated every frame.
class VulkanDynamicBuffer
{
    public:
    VulkanDynamicBuffer(VulkanBackendContext& backendContext, VkBufferUsageFlags usage, VkDeviceSize initialBytes);

    ~VulkanDynamicBuffer();

    // Ensure the buffer can hold at least neededBytes. Reallocates (doubling) if needed.
    void ensureCapacity(VkDeviceSize neededBytes);

    void*    getMapped() const;
    VkBuffer getBuffer() const;

    VulkanDynamicBuffer(const VulkanDynamicBuffer&)            = delete;
    VulkanDynamicBuffer& operator=(const VulkanDynamicBuffer&) = delete;

    private:
    // Required borrow; the context/device must outlive this allocation owner.
    VulkanBackendContext& backendContext;
    VkBufferUsageFlags    usage;
    VkBuffer              buffer = VK_NULL_HANDLE;
    VkDeviceMemory        memory = VK_NULL_HANDLE;
    // SDK-mapped view, invalidated when its allocation is replaced.
    void*        mapped        = nullptr;
    VkDeviceSize capacityBytes = 0;

    void allocate(VkDeviceSize bytes);
    void releaseAllocation();
};
