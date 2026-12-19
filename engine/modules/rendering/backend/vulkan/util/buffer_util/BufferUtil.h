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
                                        VkDeviceMemory&       bufferMemory);
    static void            createMappedBuffer(VkDevice           device,
                                              VkPhysicalDevice   physicalDevice,
                                              VkDeviceSize       size,
                                              VkBufferUsageFlags usage,
                                              VkBuffer&          buffer,
                                              VkDeviceMemory&    memory,
                                              void*&             mapped);
    static void            copyBuffer(VkDevice      device,
                                      VkCommandPool commandPool,
                                      VkQueue       graphicsQueue,
                                      VkBuffer      srcBuffer,
                                      VkBuffer      dstBuffer,
                                      VkDeviceSize  size);
    static VkCommandBuffer beginSingleTimeCommands(VkDevice device, VkCommandPool commandPool);
    static void            endSingleTimeCommands(VkDevice        device,
                                                 VkQueue         graphicsQueue,
                                                 VkCommandPool   commandPool,
                                                 VkCommandBuffer commandBuffer);
    static void            copyBufferToImage(VkDevice      device,
                                             VkCommandPool commandPool,
                                             VkQueue       graphicsQueue,
                                             VkBuffer      buffer,
                                             VkImage       image,
                                             uint32_t      width,
                                             uint32_t      height);
    static void            copyImageToBuffer(VkDevice      device,
                                             VkCommandPool commandPool,
                                             VkQueue       graphicsQueue,
                                             VkImage       image,
                                             VkBuffer      buffer,
                                             uint32_t      width,
                                             uint32_t      height);

    private:
    static void createDataBuffer(VkDevice                   device,
                                 VkPhysicalDevice           physicalDevice,
                                 VkCommandPool              commandPool,
                                 VkQueue                    graphicsQueue,
                                 std::span<const std::byte> data,
                                 VkBufferUsageFlags         usage,
                                 VkBuffer&                  buffer,
                                 VkDeviceMemory&            memory);
};
