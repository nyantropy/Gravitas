#include "VulkanSkinningBuffer.h"
#include <cstring>
#include <limits>
#include <stdexcept>
#include "BufferUtil.h"

VulkanSkinningBuffer::VulkanSkinningBuffer(VkDevice           device,
                                           VkPhysicalDevice   physicalDevice,
                                           VkDeviceSize       bytes,
                                           VkBufferUsageFlags usage)
    : device(device), bytes(bytes)
{
    if (!device || !physicalDevice || bytes == 0 || bytes > std::numeric_limits<size_t>::max())
        throw std::invalid_argument("Invalid skinned buffer allocation");
    BufferUtil::createMappedBuffer(device, physicalDevice, bytes, usage, buffer, memory, mapped);
}

VulkanSkinningBuffer::~VulkanSkinningBuffer()
{
    if (mapped)
        vkUnmapMemory(device, memory);
    if (buffer)
        vkDestroyBuffer(device, buffer, nullptr);
    if (memory)
        vkFreeMemory(device, memory, nullptr);
}

void VulkanSkinningBuffer::write(const void* data, VkDeviceSize size)
{
    if (!data || size > bytes)
        throw std::invalid_argument("Invalid skinned buffer write");
    std::memcpy(mapped, data, static_cast<size_t>(size));
}

VkBuffer VulkanSkinningBuffer::handle() const
{
    return buffer;
}

VkDeviceSize VulkanSkinningBuffer::capacity() const
{
    return bytes;
}
