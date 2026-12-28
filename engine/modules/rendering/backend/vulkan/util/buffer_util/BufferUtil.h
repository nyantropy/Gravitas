#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>
#include <vulkan/vulkan.h>

struct GtsStaticVertex;

class BufferUtil
{
    public:
    static void            createVertexBuffer(VkDevice                         device,
                                              VkPhysicalDevice                 physicalDevice,
                                              VkCommandPool                    commandPool,
                                              VkQueue                          graphicsQueue,
                                              std::span<const GtsStaticVertex> vertices,
                                              VkBuffer&                        vertexBuffer,
                                              VkDeviceMemory&                  vertexBufferMemory);
    static void            createIndexBuffer(VkDevice                  device,
                                             VkCommandPool             commandPool,
                                             VkQueue                   graphicsQueue,
                                             VkPhysicalDevice          physicalDevice,
                                             std::span<const uint32_t> indices,
                                             VkBuffer&                 indexBuffer,
                                             VkDeviceMemory&           indexBufferMemory);
    static void            createUniformBuffers(VkDevice                     device,
                                                VkPhysicalDevice             physicalDevice,
                                                std::vector<VkBuffer>&       uniformBuffers,
                                                std::vector<VkDeviceMemory>& uniformBuffersMemory,
                                                std::vector<void*>&          uniformBuffersMapped,
                                                uint32_t                     framesInFlight,
                                                VkDeviceSize                 size);
    static void            createBuffer(VkDevice              device,
                                        VkPhysicalDevice      physicalDevice,
                                        VkDeviceSize          size,
                                        VkBufferUsageFlags    usage,
                                        VkMemoryPropertyFlags properties,
                                        VkBuffer&             buffer,
                                        VkDeviceMemory&       bufferMemory,
                                        VkMemoryPropertyFlags preferred = 0);
    static void            createMappedBuffer(VkDevice              device,
                                              VkPhysicalDevice      physicalDevice,
                                              VkDeviceSize          size,
                                              VkBufferUsageFlags    usage,
                                              VkBuffer&             buffer,
                                              VkDeviceMemory&       memory,
                                              void*&                mapped,
                                              VkMemoryPropertyFlags preferred = 0);
    static void            copyBuffer(VkDevice      device,
                                      VkCommandPool commandPool,
                                      VkQueue       graphicsQueue,
                                      VkBuffer      srcBuffer,
                                      VkBuffer      dstBuffer,
                                      VkDeviceSize  size);
    static VkCommandBuffer beginSingleTimeCommands(VkDevice device, VkCommandPool commandPool);
    // On success the caller frees the command buffer after the supplied fence signals.
    static void submitSingleTimeCommands(VkDevice        device,
                                         VkQueue         graphicsQueue,
                                         VkCommandPool   commandPool,
                                         VkCommandBuffer commandBuffer,
                                         VkFence         fence);
    static void endSingleTimeCommands(VkDevice        device,
                                      VkQueue         graphicsQueue,
                                      VkCommandPool   commandPool,
                                      VkCommandBuffer commandBuffer);

    static void createDataBuffer(VkDevice                   device,
                                 VkPhysicalDevice           physicalDevice,
                                 VkCommandPool              commandPool,
                                 VkQueue                    graphicsQueue,
                                 std::span<const std::byte> data,
                                 VkBufferUsageFlags         usage,
                                 VkBuffer&                  buffer,
                                 VkDeviceMemory&            memory);
};
