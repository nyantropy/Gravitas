#include "VulkanSkinningBuffer.h"
#include <cstring>
#include <limits>
#include <stdexcept>
#include "BufferUtil.h"
#include "VulkanBackendContext.h"

VulkanSkinningBuffer::VulkanSkinningBuffer(const VulkanBackendContext& context,
                                           std::span<const std::byte>  data,
                                           VkBufferUsageFlags          usage)
    : device(context.device()), bytes(data.size_bytes())
{
    BufferUtil::createDataBuffer(
        device, context.physicalDevice(), context.commandPool(), context.graphicsQueue(), data, usage, buffer, memory);
}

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

void VulkanSkinningBuffer::write(const void* data, VkDeviceSize size, VkDeviceSize offset)
{
    if (!mapped || !data || offset > bytes || size > bytes - offset)
        throw std::invalid_argument("Invalid skinned buffer write");
    std::memcpy(static_cast<std::byte*>(mapped) + offset, data, static_cast<size_t>(size));
}

VkBuffer VulkanSkinningBuffer::handle() const
{
    return buffer;
}

VkDeviceSize VulkanSkinningBuffer::capacity() const
{
    return bytes;
}
