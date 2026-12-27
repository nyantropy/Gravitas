#pragma once

#include <cstddef>
#include <span>
#include <vulkan/vulkan.h>

class VulkanBackendContext;

// Backend-private mapped allocation shared by skinned geometry and palette resources.
// Only palettes and placement indices stay mapped. Mesh data is staged once into device-local memory.
class VulkanSkinningBuffer
{
    public:
    VulkanSkinningBuffer(const VulkanBackendContext& context,
                         std::span<const std::byte>  data,
                         VkBufferUsageFlags          usage);
    VulkanSkinningBuffer(VkDevice           device,
                         VkPhysicalDevice   physicalDevice,
                         VkDeviceSize       bytes,
                         VkBufferUsageFlags usage);
    ~VulkanSkinningBuffer();
    VulkanSkinningBuffer(const VulkanSkinningBuffer&)            = delete;
    VulkanSkinningBuffer& operator=(const VulkanSkinningBuffer&) = delete;

    VkBuffer     handle() const;
    VkDeviceSize capacity() const;
    void         write(const void* data, VkDeviceSize size, VkDeviceSize offset = 0);

    private:
    VkDevice       device;
    VkDeviceSize   bytes;
    VkBuffer       buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    void*          mapped = nullptr;
};
