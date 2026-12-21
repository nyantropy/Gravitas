#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>
#include <vulkan/vulkan.h>

#include "GraphicsConstants.h"

class VulkanBackendContext;

struct MeshBufferRange
{
    VkBuffer     buffer   = VK_NULL_HANDLE;
    VkDeviceSize offset   = 0;
    VkDeviceSize capacity = 0;
    std::byte*   mapped   = nullptr;
};

class ProceduralMeshPool
{
    public:
    explicit ProceduralMeshPool(VulkanBackendContext& context);
    MeshBufferRange allocate(VkDeviceSize bytes);
    void            retire(MeshBufferRange& slice);
    void            beginFrame(uint32_t frame);

    private:
    struct Page
    {
        Page(VulkanBackendContext& context, VkDeviceSize capacity);
        ~Page();
        Page(const Page&)            = delete;
        Page& operator=(const Page&) = delete;

        VkDevice                  device;
        VkBuffer                  buffer = VK_NULL_HANDLE;
        VkDeviceMemory            memory = VK_NULL_HANDLE;
        void*                     mapped = nullptr;
        VkDeviceSize              capacity;
        size_t                    slotCount;
        std::vector<VkDeviceSize> available;
    };

    VulkanBackendContext&                                                             context;
    std::unordered_map<VkDeviceSize, std::vector<VkBuffer>>                           nonFullPages;
    std::unordered_map<VkBuffer, std::unique_ptr<Page>>                               buffers;
    std::array<std::vector<MeshBufferRange>, GraphicsConstants::MAX_FRAMES_IN_FLIGHT> retired;
    uint32_t                                                                          currentFrame = 0;
};
