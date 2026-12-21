#pragma once

#include <cstdint>
#include <span>
#include <vulkan/vulkan.h>

class VulkanBackendContext;

// A single graphics-queue transfer can overlap preparation of the next texture.
// Only the upload service owns the staging buffer and transfer command.
class VulkanTextureUpload
{
    public:
    struct Mip
    {
        uint32_t                 width;
        uint32_t                 height;
        std::span<const uint8_t> bytes;
    };

    explicit VulkanTextureUpload(VulkanBackendContext& context);
    ~VulkanTextureUpload();
    VulkanTextureUpload(const VulkanTextureUpload&)            = delete;
    VulkanTextureUpload& operator=(const VulkanTextureUpload&) = delete;

    void submit(VkImage image, std::span<const Mip> mips);
    void releaseIfComplete();
    void beforeDestroyImage(VkImage image) noexcept;

    private:
    VulkanBackendContext& context;
    VkBuffer              staging  = VK_NULL_HANDLE;
    VkDeviceMemory        memory   = VK_NULL_HANDLE;
    void*                 mapped   = nullptr;
    VkDeviceSize          capacity = 0;
    VkFence               fence    = VK_NULL_HANDLE;
    VkCommandBuffer       commands = VK_NULL_HANDLE;
    VkImage               pending  = VK_NULL_HANDLE;

    void finish();
    void releaseStaging();
};
